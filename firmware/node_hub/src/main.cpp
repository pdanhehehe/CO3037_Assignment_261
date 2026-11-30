#include <Arduino.h>
#include <ArduinoJson.h>
#include <Arduino_MQTT_Client.h>
#include <Espressif_Updater.h>
#include <OTA_Firmware_Update.h>
#include <PubSubClient.h>
#include <ThingsBoard.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <esp_now.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

#include <array>

#include "garden_protocol.h"
#include "version.h"

#if __has_include("config.h")
#include "config.h"
#else
#error "Missing include/config.h - copy include/config.example.h to include/config.h and fill in your values."
#endif

#ifndef LOCAL_MQTT_USERNAME
#define LOCAL_MQTT_USERNAME ""
#endif
#ifndef LOCAL_MQTT_PASSWORD
#define LOCAL_MQTT_PASSWORD ""
#endif

namespace {
constexpr char kTelemetryTopic[] = "garden/node_garden/telemetry";
constexpr char kHubAvailabilityTopic[] = "garden/node_hub/availability";
constexpr char kPumpCommandTopic[] = "cmnd/garden_relay/POWER1";
constexpr uint32_t kReconnectIntervalMs = 5000;
constexpr uint32_t kNtpValidEpoch = 1700000000UL;
constexpr uint16_t kOtaPacketSize = 4096;
constexpr uint16_t kOtaMqttReceiveBuffer = kOtaPacketSize + 128;
constexpr uint16_t kOtaMqttSendBuffer = 512;

WiFiClient localWifiClient;
PubSubClient localMqtt(localWifiClient);
WebServer webServer(80);
QueueHandle_t packetQueue = nullptr;
QueueHandle_t telemetryQueue = nullptr;
QueueHandle_t pumpCommandQueue = nullptr;
portMUX_TYPE statsMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t invalidPacketCount = 0;
volatile uint32_t queueDropCount = 0;
volatile uint32_t telemetryQueueDropCount = 0;
volatile bool localMqttConnected = false;

struct PumpCommand {
    char state[4];
    uint32_t queuedAtMs;
};
using TelemetryPayload = char[384];

WiFiClient coreIotWifiClient;
Arduino_MQTT_Client coreIotMqttClient(coreIotWifiClient);
OTA_Firmware_Update<> otaFirmwareUpdate;
const std::array<IAPI_Implementation *, 1U> otaApis = {&otaFirmwareUpdate};
ThingsBoard coreIot(coreIotMqttClient, kOtaMqttReceiveBuffer, kOtaMqttSendBuffer,
                    Default_Max_Stack_Size, otaApis);
Espressif_Updater<> firmwareUpdater;

garden_packet_t latestPacket{};
bool havePacket = false;
uint32_t lastPacketAtMs = 0;
uint16_t previousSeq = 0;
bool havePreviousSeq = false;
uint32_t lostPacketCount = 0;
uint32_t sequenceAnomalyCount = 0;
uint32_t lastLocalMqttAttemptMs = 0;
uint32_t lastCoreIotAttemptMs = 0;
bool firmwareInfoSent = false;
bool otaRequestStarted = false;

void countInvalidPacket() {
    portENTER_CRITICAL(&statsMux);
    ++invalidPacketCount;
    portEXIT_CRITICAL(&statsMux);
}

void countQueueDrop() {
    portENTER_CRITICAL(&statsMux);
    ++queueDropCount;
    portEXIT_CRITICAL(&statsMux);
}

void receivePacket(const uint8_t *data, int length) {
    if (length != static_cast<int>(sizeof(garden_packet_t))) {
        countInvalidPacket();
        return;
    }

    garden_packet_t packet;
    memcpy(&packet, data, sizeof(packet));
    if (packet.version != GARDEN_PACKET_VERSION || packet.node_id != GARDEN_NODE_ID_GARDEN) {
        countInvalidPacket();
        return;
    }

    if (packetQueue == nullptr || xQueueSend(packetQueue, &packet, 0) != pdTRUE) {
        countQueueDrop();
    }
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onEspNowReceive(const esp_now_recv_info_t *, const uint8_t *data, int length) {
    receivePacket(data, length);
}
#else
void onEspNowReceive(const uint8_t *, const uint8_t *data, int length) {
    receivePacket(data, length);
}
#endif

void publishTelemetry(const garden_packet_t &packet) {
    if (!localMqttConnected || telemetryQueue == nullptr) {
        return;
    }

    StaticJsonDocument<384> document;
    const time_t now = time(nullptr);
    if (now >= static_cast<time_t>(kNtpValidEpoch)) {
        document["ts"] = static_cast<uint64_t>(now) * 1000ULL;
    }
    document["seq"] = packet.seq;
    if (!isnan(packet.soil_moisture)) document["soil_moisture"] = packet.soil_moisture;
    document["soil_raw"] = packet.soil_raw;
    if (!isnan(packet.air_temperature)) document["air_temperature"] = packet.air_temperature;
    if (!isnan(packet.air_humidity)) document["air_humidity"] = packet.air_humidity;
    document["ble_seq"] = packet.ble_seq;
    document["ble_connected"] = packet.ble_connected ? 1 : 0;

    char payload[384];
    const size_t length = serializeJson(document, payload, sizeof(payload));
    if (length == 0 || xQueueSend(telemetryQueue, &payload, 0) != pdTRUE) {
        portENTER_CRITICAL(&statsMux);
        ++telemetryQueueDropCount;
        portEXIT_CRITICAL(&statsMux);
    }
}

void processPackets() {
    garden_packet_t packet;
    while (packetQueue != nullptr && xQueueReceive(packetQueue, &packet, 0) == pdTRUE) {
        if (havePreviousSeq) {
            const uint16_t delta = static_cast<uint16_t>(packet.seq - previousSeq);
            if (delta > 1 && delta < 0x8000) {
                lostPacketCount += static_cast<uint32_t>(delta - 1);
            } else if (delta == 0 || delta >= 0x8000) {
                ++sequenceAnomalyCount;
            }
        }
        if (!havePreviousSeq || static_cast<uint16_t>(packet.seq - previousSeq) < 0x8000) {
            previousSeq = packet.seq;
            havePreviousSeq = true;
        }

        latestPacket = packet;
        havePacket = true;
        lastPacketAtMs = millis();
        Serial.printf(
            "[node_hub] rx seq=%u soil=%.1f%% raw=%u air=%.2fC/%.1f%% ble_seq=%u ble=%u lost=%lu\n",
            static_cast<unsigned>(packet.seq), static_cast<double>(packet.soil_moisture),
            static_cast<unsigned>(packet.soil_raw), static_cast<double>(packet.air_temperature),
            static_cast<double>(packet.air_humidity), static_cast<unsigned>(packet.ble_seq),
            static_cast<unsigned>(packet.ble_connected), static_cast<unsigned long>(lostPacketCount));
        publishTelemetry(packet);
    }
}

void handleRoot() {
    static const char page[] PROGMEM = R"HTML(
<!doctype html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>node_hub | Vườn thông minh</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#f1f6f2;color:#173329;font:16px system-ui,sans-serif}
main{max-width:760px;margin:0 auto;padding:24px 16px}.card{background:white;border:1px solid #dce8df;border-radius:16px;padding:18px;margin:12px 0;box-shadow:0 5px 18px #163a2510}
h1{margin:0;font-size:1.55rem}.muted{color:#658074}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:10px}
.value{font-size:1.55rem;font-weight:700;margin-top:6px}.label{font-size:.9rem;color:#658074}.status{font-weight:700}
button{border:0;border-radius:10px;padding:12px 20px;font:inherit;font-weight:700;background:#18764f;color:#fff;margin-right:8px;cursor:pointer}
button.off{background:#a9433b}#message{min-height:1.4em;color:#a9433b}
</style></head><body><main>
<header class="card"><h1>Vườn thông minh · node_hub</h1><div class="muted">Thiết bị phục vụ trực tiếp trong mạng nội bộ</div></header>
<section class="card"><h2>Số đo mới nhất</h2><div class="grid">
<div><div class="label">Độ ẩm đất</div><div class="value" id="soil">--</div></div>
<div><div class="label">Giá trị ADC đất</div><div class="value" id="raw">--</div></div>
<div><div class="label">Nhiệt độ không khí</div><div class="value" id="temp">--</div></div>
<div><div class="label">Độ ẩm không khí</div><div class="value" id="humidity">--</div></div>
</div><p>BLE: <span class="status" id="ble">--</span> · gói <span id="seq">--</span> · tuổi gói <span id="age">--</span> giây</p>
<p>ESP-NOW mất: <span id="lost">0</span> · MQTT: <span class="status" id="mqtt">--</span></p></section>
<section class="card"><h2>Điều khiển bơm</h2><button onclick="setPump('ON')">Bật bơm</button><button class="off" onclick="setPump('OFF')">Tắt bơm</button><p id="message"></p></section>
<footer class="muted">Firmware <span id="version">--</span> · uptime <span id="uptime">--</span> giây</footer>
</main><script>
const byId=id=>document.getElementById(id);const fmt=(v,suffix='')=>v===undefined||v===null?'--':`${v}${suffix}`;
async function refresh(){try{const r=await fetch('/api/status',{cache:'no-store'});const d=await r.json();
byId('soil').textContent=fmt(d.soil_moisture,'%');byId('raw').textContent=fmt(d.soil_raw);
byId('temp').textContent=fmt(d.air_temperature,' °C');byId('humidity').textContent=fmt(d.air_humidity,'%');
byId('ble').textContent=d.ble_connected?'Đã kết nối':'Mất kết nối';byId('seq').textContent=fmt(d.seq);
byId('age').textContent=fmt(d.packet_age_seconds);byId('lost').textContent=d.lost_packets;
byId('mqtt').textContent=d.mqtt_connected?'Đang kết nối':'Mất kết nối';byId('version').textContent=d.firmware_version;
byId('uptime').textContent=d.uptime_seconds;}catch(e){byId('message').textContent='Không đọc được trạng thái thiết bị.'}}
async function setPump(value){byId('message').textContent='Đang gửi lệnh…';try{const r=await fetch('/api/pump',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({state:value})});const d=await r.json();byId('message').textContent=r.ok?`Đã gửi lệnh ${value}.`:(d.error||'Gửi lệnh thất bại.')}catch(e){byId('message').textContent='Không kết nối được với node_hub.'}}
refresh();setInterval(refresh,2000);
</script></body></html>)HTML";
    webServer.send_P(200, "text/html; charset=utf-8", page);
}

void handleStatus() {
    StaticJsonDocument<512> document;
    uint32_t invalidCount;
    uint32_t receiveQueueDrops;
    uint32_t mqttQueueDrops;
    portENTER_CRITICAL(&statsMux);
    invalidCount = invalidPacketCount;
    receiveQueueDrops = queueDropCount;
    mqttQueueDrops = telemetryQueueDropCount;
    portEXIT_CRITICAL(&statsMux);

    document["has_packet"] = havePacket;
    if (havePacket) {
        document["seq"] = latestPacket.seq;
        if (!isnan(latestPacket.soil_moisture)) document["soil_moisture"] = latestPacket.soil_moisture;
        document["soil_raw"] = latestPacket.soil_raw;
        if (!isnan(latestPacket.air_temperature)) document["air_temperature"] = latestPacket.air_temperature;
        if (!isnan(latestPacket.air_humidity)) document["air_humidity"] = latestPacket.air_humidity;
        document["ble_seq"] = latestPacket.ble_seq;
        document["ble_connected"] = latestPacket.ble_connected != 0;
        document["packet_age_seconds"] = (millis() - lastPacketAtMs) / 1000;
    }
    document["lost_packets"] = lostPacketCount;
    document["sequence_anomalies"] = sequenceAnomalyCount;
    document["invalid_packets"] = invalidCount;
    document["queue_drops"] = receiveQueueDrops;
    document["mqtt_queue_drops"] = mqttQueueDrops;
    document["mqtt_connected"] = localMqttConnected;
    document["uptime_seconds"] = millis() / 1000;
    document["firmware_version"] = FW_VERSION;
    String body;
    serializeJson(document, body);
    webServer.send(200, "application/json; charset=utf-8", body);
}

void handlePumpCommand() {
    StaticJsonDocument<96> request;
    const DeserializationError error = deserializeJson(request, webServer.arg("plain"));
    const char *requestedState = request["state"] | "";
    if (error || (strcmp(requestedState, "ON") != 0 && strcmp(requestedState, "OFF") != 0)) {
        webServer.send(400, "application/json", "{\"error\":\"state must be ON or OFF\"}");
        return;
    }
    if (!localMqttConnected || pumpCommandQueue == nullptr) {
        webServer.send(503, "application/json", "{\"error\":\"local MQTT broker not connected\"}");
        return;
    }
    PumpCommand command{};
    memcpy(command.state, requestedState, strlen(requestedState) + 1);
    command.queuedAtMs = millis();
    if (xQueueSend(pumpCommandQueue, &command, 0) != pdTRUE) {
        webServer.send(503, "application/json", "{\"error\":\"pump command queue is full\"}");
        return;
    }
    Serial.printf("[node_hub] local web pump command queued=%s\n", requestedState);
    webServer.send(200, "application/json", "{\"ok\":true}");
}

void connectWifi() {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("[node_hub] Connecting to Wi-Fi");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print('.');
    }
    Serial.println();
    Serial.printf("[node_hub] IP=%s MAC=%s channel=%u RSSI=%d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.macAddress().c_str(),
                  static_cast<unsigned>(WiFi.channel()), WiFi.RSSI());
}

bool initializeEspNow() {
    packetQueue = xQueueCreate(12, sizeof(garden_packet_t));
    if (packetQueue == nullptr) {
        Serial.println("[node_hub] ERROR: could not create ESP-NOW queue");
        return false;
    }
    if (esp_now_init() != ESP_OK) {
        Serial.println("[node_hub] ERROR: esp_now_init failed");
        return false;
    }
    if (esp_now_register_recv_cb(onEspNowReceive) != ESP_OK) {
        Serial.println("[node_hub] ERROR: ESP-NOW receive callback registration failed");
        return false;
    }
    Serial.println("[node_hub] ESP-NOW receiver ready");
    return true;
}

void maintainLocalMqtt() {
    if (localMqtt.connected() || WiFi.status() != WL_CONNECTED) return;
    const uint32_t now = millis();
    if (now - lastLocalMqttAttemptMs < kReconnectIntervalMs) return;
    lastLocalMqttAttemptMs = now;
    Serial.printf("[node_hub] Connecting local MQTT %s:%u\n", LOCAL_MQTT_HOST,
                  static_cast<unsigned>(LOCAL_MQTT_PORT));

    const bool connected = (strlen(LOCAL_MQTT_USERNAME) > 0)
        ? localMqtt.connect("node_hub", LOCAL_MQTT_USERNAME, LOCAL_MQTT_PASSWORD,
                            kHubAvailabilityTopic, 1, true, "offline")
        : localMqtt.connect("node_hub", kHubAvailabilityTopic, 1, true, "offline");
    if (connected) {
        localMqtt.publish(kHubAvailabilityTopic, "online", true);
        Serial.println("[node_hub] local MQTT connected");
    } else {
        Serial.printf("[node_hub] local MQTT connect failed state=%d\n", localMqtt.state());
    }
}

void updateFinished(const bool &success) {
    if (success) {
        Serial.println("[node_hub] OTA verified; rebooting into the updated partition");
        ESP.restart();
    }
    Serial.println("[node_hub] OTA failed; continuing with the current firmware");
}

void updateProgress(const size_t &current, const size_t &total) {
    if (total > 0) {
        Serial.printf("[node_hub] OTA progress %.1f%% (%u/%u bytes)\n",
                      100.0 * static_cast<double>(current) / static_cast<double>(total),
                      static_cast<unsigned>(current), static_cast<unsigned>(total));
    }
}

void updateStarting() {
    Serial.println("[node_hub] OTA download starting");
}

void maintainCoreIot() {
    if (WiFi.status() != WL_CONNECTED ||
        strcmp(COREIOT_ACCESS_TOKEN, "node-hub-device-access-token") == 0) return;

    const uint32_t now = millis();
    if (!coreIot.connected()) {
        if (now - lastCoreIotAttemptMs < kReconnectIntervalMs) return;
        lastCoreIotAttemptMs = now;
        Serial.printf("[node_hub] Connecting to CoreIOT %s:%u\n", COREIOT_HOST,
                      static_cast<unsigned>(COREIOT_PORT));
        if (!coreIot.connect(COREIOT_HOST, COREIOT_ACCESS_TOKEN, COREIOT_PORT)) {
            Serial.println("[node_hub] CoreIOT connection failed");
            return;
        }
        Serial.println("[node_hub] CoreIOT connected");
        firmwareInfoSent = false;
        otaRequestStarted = false;
    }

    if (!firmwareInfoSent) {
        firmwareInfoSent = otaFirmwareUpdate.Firmware_Send_Info(FW_TITLE, FW_VERSION);
        if (firmwareInfoSent) {
            Serial.printf("[node_hub] CoreIOT firmware reported: %s v%s\n", FW_TITLE, FW_VERSION);
        }
    }
    if (firmwareInfoSent && !otaRequestStarted) {
        const OTA_Update_Callback callback(FW_TITLE, FW_VERSION, &firmwareUpdater,
                                          &updateFinished, &updateProgress, &updateStarting,
                                          12U, kOtaPacketSize);
        otaRequestStarted = otaFirmwareUpdate.Start_Firmware_Update(callback);
        if (otaRequestStarted) Serial.println("[node_hub] OTA update listener ready");
    }
    coreIot.loop();
}

void mqttServiceTask(void *) {
    for (;;) {
        maintainLocalMqtt();
        localMqtt.loop();
        localMqttConnected = localMqtt.connected();

        if (localMqttConnected) {
            TelemetryPayload payload;
            while (telemetryQueue != nullptr && xQueueReceive(telemetryQueue, &payload, 0) == pdTRUE) {
                if (!localMqtt.publish(kTelemetryTopic, payload, false)) {
                    Serial.println("[node_hub] MQTT telemetry publish failed");
                }
            }
            PumpCommand command{};
            while (pumpCommandQueue != nullptr && xQueueReceive(pumpCommandQueue, &command, 0) == pdTRUE) {
                if (millis() - command.queuedAtMs > 2000) {
                    Serial.println("[node_hub] stale pump command discarded");
                    continue;
                }
                if (localMqtt.publish(kPumpCommandTopic, command.state, false)) {
                    Serial.printf("[node_hub] MQTT pump command=%s\n", command.state);
                } else {
                    Serial.println("[node_hub] MQTT pump command failed");
                }
            }
        } else {
            TelemetryPayload stalePayload;
            while (telemetryQueue != nullptr && xQueueReceive(telemetryQueue, &stalePayload, 0) == pdTRUE) {}
            PumpCommand staleCommand{};
            while (pumpCommandQueue != nullptr && xQueueReceive(pumpCommandQueue, &staleCommand, 0) == pdTRUE) {
                Serial.println("[node_hub] pump command discarded while MQTT is offline");
            }
        }

        maintainCoreIot();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void maintainWifi() {
    if (WiFi.status() == WL_CONNECTED) return;
    static uint32_t lastAttemptMs = 0;
    const uint32_t now = millis();
    if (now - lastAttemptMs >= kReconnectIntervalMs) {
        lastAttemptMs = now;
        Serial.println("[node_hub] Wi-Fi lost; reconnecting");
        WiFi.reconnect();
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.printf("\n[node_hub] %s v%s\n", FW_TITLE, FW_VERSION);

    connectWifi();
    configTime(0, 0, "pool.ntp.org", "time.google.com");

    localMqtt.setServer(LOCAL_MQTT_HOST, LOCAL_MQTT_PORT);
    localMqtt.setBufferSize(512);
    if (strcmp(COREIOT_ACCESS_TOKEN, "node-hub-device-access-token") == 0) {
        Serial.println("[node_hub] CoreIOT OTA disabled until the private device token is configured");
    }

    if (!initializeEspNow()) {
        Serial.println("[node_hub] ESP-NOW initialization incomplete");
    }
    telemetryQueue = xQueueCreate(12, sizeof(TelemetryPayload));
    pumpCommandQueue = xQueueCreate(4, sizeof(PumpCommand));
    if (telemetryQueue == nullptr || pumpCommandQueue == nullptr) {
        Serial.println("[node_hub] ERROR: could not create MQTT queues");
    }

    webServer.on("/", HTTP_GET, handleRoot);
    webServer.on("/api/status", HTTP_GET, handleStatus);
    webServer.on("/api/pump", HTTP_POST, handlePumpCommand);
    webServer.begin();
    Serial.printf("[node_hub] local web server ready at http://%s/\n",
                  WiFi.localIP().toString().c_str());
    if (xTaskCreate(mqttServiceTask, "mqtt-service", 8192, nullptr, 1, nullptr) != pdPASS) {
        Serial.println("[node_hub] ERROR: could not start MQTT service task");
    }
}

void loop() {
    maintainWifi();
    processPackets();
    webServer.handleClient();
    delay(2);
}
