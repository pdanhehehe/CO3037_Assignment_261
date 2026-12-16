#include <Arduino.h>
#include <array>
#include <ArduinoJson.h>
#include <Arduino_MQTT_Client.h>
#include <ESPmDNS.h>
#include <PubSubClient.h>
#include <ThingsBoard.h>
#include <OTA_Firmware_Update.h>
#include <Espressif_Updater.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WebServer.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <time.h>
#include <cmath>
#include <cstring>

#include "config.h"
#include "garden_protocol.h"
#include "version.h"

#ifndef WIFI_SSID
#error "Copy include/config.example.h to include/config.h and set Wi-Fi credentials"
#endif

namespace {
constexpr char TELEMETRY_TOPIC[] = "garden/node_garden/telemetry";
constexpr char AVAILABILITY_TOPIC[] = "garden/node_hub/availability";
constexpr char PUMP_COMMAND_TOPIC[] = "cmnd/garden_relay/POWER1";
constexpr char PUMP_STATE_TOPIC[] = "stat/garden_relay/POWER1";
constexpr char RELAY_STATE_TOPIC[] = "tele/garden_relay/STATE";
constexpr uint32_t MQTT_RETRY_MS = 5000;
constexpr uint32_t TB_RETRY_MS = 15000;
constexpr uint32_t WIFI_RETRY_MS = 10000;
constexpr uint32_t WEB_PORT = 80;

struct ReceivedPacket {
  garden_packet_t packet;
};

WiFiClient localMqttNetwork;
PubSubClient localMqtt(localMqttNetwork);
WebServer webServer(WEB_PORT);
QueueHandle_t packetQueue = nullptr;
garden_packet_t latestPacket{};
bool hasPacket = false;
uint32_t lastPacketAt = 0;
String pumpState = "unknown";
uint32_t lastMqttAttempt = 0;
uint32_t lastTbAttempt = 0;
bool firmwareInfoSent = false;
bool otaRequestStarted = false;

WiFiClient tbNetwork;
Arduino_MQTT_Client tbMqtt(tbNetwork);
OTA_Firmware_Update<> ota;
const std::array<IAPI_Implementation *, 1> tbApis = {&ota};
ThingsBoard tb(tbMqtt, 4096, 1024, Default_Max_Stack_Size, tbApis);
Espressif_Updater<> updater;

void onEspNowReceive(const uint8_t *mac, const uint8_t *data, int length) {
  if (length != static_cast<int>(sizeof(garden_packet_t)) || packetQueue == nullptr) return;
  ReceivedPacket received{};
  memcpy(&received.packet, data, sizeof(received.packet));
  if (received.packet.version != GARDEN_PROTOCOL_VERSION ||
      received.packet.node_id != GARDEN_NODE_ID_GARDEN) return;
  if (strlen(NODE_GARDEN_MAC) == 17) {
    uint8_t expected[6]{};
    if (sscanf(NODE_GARDEN_MAC, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &expected[0], &expected[1],
               &expected[2], &expected[3], &expected[4], &expected[5]) == 6 &&
        memcmp(mac, expected, sizeof(expected)) != 0) return;
  }
  xQueueSend(packetQueue, &received, 0);
}

void publishTelemetry(const garden_packet_t &packet) {
  StaticJsonDocument<384> doc;
  time_t now = time(nullptr);
  if (now > 1700000000) doc["ts"] = static_cast<uint64_t>(now) * 1000ULL;
  doc["seq"] = packet.seq;
  if (isfinite(packet.soil_moisture)) doc["soil_moisture"] = packet.soil_moisture;
  doc["soil_raw"] = packet.soil_raw;
  if (isfinite(packet.air_temperature)) doc["air_temperature"] = packet.air_temperature;
  if (isfinite(packet.air_humidity)) doc["air_humidity"] = packet.air_humidity;
  doc["ble_seq"] = packet.ble_seq;
  doc["ble_connected"] = packet.ble_connected ? 1 : 0;
  char payload[384];
  const size_t length = serializeJson(doc, payload, sizeof(payload));
  if (length && localMqtt.connected()) {
    localMqtt.publish(TELEMETRY_TOPIC, reinterpret_cast<const uint8_t *>(payload), length, false);
  }
}

void onMqttMessage(char *topic, uint8_t *payload, unsigned int length) {
  String body;
  body.reserve(length + 1);
  for (unsigned int i = 0; i < length; ++i) body += static_cast<char>(payload[i]);
  if (strcmp(topic, PUMP_STATE_TOPIC) == 0) {
    body.trim();
    pumpState = body;
  } else if (strcmp(topic, RELAY_STATE_TOPIC) == 0) {
    StaticJsonDocument<512> state;
    if (deserializeJson(state, body) == DeserializationError::Ok && state["POWER1"].is<const char *>()) {
      pumpState = state["POWER1"].as<String>();
    }
  }
}

bool publishPumpCommand(const String &state) {
  if (state != "ON" && state != "OFF") return false;
  return localMqtt.connected() && localMqtt.publish(PUMP_COMMAND_TOPIC, state.c_str(), false);
}

String makeStatusJson() {
  garden_packet_t packet{};
  bool available;
  String pump;
  packet = latestPacket;
  available = hasPacket;
  pump = pumpState;

  StaticJsonDocument<512> doc;
  doc["device"] = "node-hub";
  doc["online"] = WiFi.status() == WL_CONNECTED;
  doc["ip"] = WiFi.localIP().toString();
  doc["mqtt_connected"] = localMqtt.connected();
  doc["pump"] = pump;
  doc["has_telemetry"] = available;
  if (available) {
    doc["seq"] = packet.seq;
    if (isfinite(packet.soil_moisture)) doc["soil_moisture"] = packet.soil_moisture;
    doc["soil_raw"] = packet.soil_raw;
    if (isfinite(packet.air_temperature)) doc["air_temperature"] = packet.air_temperature;
    if (isfinite(packet.air_humidity)) doc["air_humidity"] = packet.air_humidity;
    doc["ble_seq"] = packet.ble_seq;
    doc["ble_connected"] = packet.ble_connected == 1;
    doc["received_ms"] = millis() - lastPacketAt;
  }
  String result;
  serializeJson(doc, result);
  return result;
}

const char HUB_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Garden node hub</title><style>
*{box-sizing:border-box}body{margin:0;background:#0b1320;color:#e9f1eb;font:16px system-ui,sans-serif}.wrap{max-width:850px;margin:auto;padding:28px 18px}.head,.card{background:#111d2b;border:1px solid #24394a;border-radius:18px;padding:22px;margin-bottom:16px}.head{display:flex;justify-content:space-between;align-items:center;gap:12px}h1{font-size:1.5rem;margin:0 0 6px}.muted{color:#9db0bf}.dot{color:#57d69a}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:12px}.metric{background:#172637;border-radius:13px;padding:16px}.metric span{display:block;color:#9db0bf;font-size:.85rem}.metric b{font-size:1.4rem}.actions{display:flex;gap:10px;margin-top:14px}.actions button{flex:1;border:0;border-radius:12px;padding:13px;font-weight:700;font-size:1rem;cursor:pointer}.on{background:#57d69a;color:#10231b}.off{background:#e9f1eb;color:#12202d}#notice{min-height:1.2em;color:#f0c879}@media(max-width:500px){.head{align-items:flex-start;flex-direction:column}}
</style></head><body><main class="wrap"><section class="head"><div><h1>Smart Mini Garden · Node Hub</h1><div class="muted">ESP-NOW monitoring and pump control</div></div><div><span class="dot">●</span> <span id="online">Loading...</span></div></section><section class="card"><div class="grid"><div class="metric"><span>Soil moisture</span><b id="soil">--</b></div><div class="metric"><span>Air temperature</span><b id="temp">--</b></div><div class="metric"><span>Air humidity</span><b id="humidity">--</b></div><div class="metric"><span>BLE</span><b id="ble">--</b></div></div></section><section class="card"><h2>Pump · POWER1</h2><div>State: <b id="pump">unknown</b></div><div class="actions"><button class="on" onclick="setPump('ON')">ON</button><button class="off" onclick="setPump('OFF')">OFF</button></div><p id="notice" class="muted"></p></section><section class="card muted">Last packet · seq <b id="seq">--</b> · Wi-Fi <b id="ip">--</b> · MQTT <b id="mqtt">--</b></section></main><script>
const val=(v,suffix='')=>v===null||v===undefined?'--':`${v}${suffix}`;async function refresh(){try{const r=await fetch('/api/status',{cache:'no-store'});const d=await r.json();online.textContent=d.online?'node-hub online':'Wi-Fi lost';soil.textContent=val(d.soil_moisture,'%');temp.textContent=val(d.air_temperature,' °C');humidity.textContent=val(d.air_humidity,'% RH');ble.textContent=d.ble_connected?'Connected':'Disconnected';pump.textContent=d.pump||'unknown';seq.textContent=val(d.seq);ip.textContent=d.ip||'--';mqtt.textContent=d.mqtt_connected?'connected':'disconnected'}catch{online.textContent='cannot read status'}}async function setPump(state){notice.textContent='Sending command...';try{const r=await fetch('/api/pump',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({state})});const d=await r.json();notice.textContent=d.ok?'Command sent; the state will update from the relay.':(d.error||'Command failed')}catch{notice.textContent='Cannot reach node-hub'}}refresh();setInterval(refresh,2000);
</script></body></html>)HTML";

void configureWebServer() {
  webServer.on("/", HTTP_GET, []() {
    webServer.send_P(200, "text/html; charset=utf-8", HUB_PAGE);
  });
  webServer.on("/api/status", HTTP_GET, []() {
    webServer.send(200, "application/json", makeStatusJson());
  });
  webServer.on("/api/pump", HTTP_POST, []() {
    StaticJsonDocument<96> doc;
    DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
    String state;
    if (!error && doc["state"].is<const char *>()) state = doc["state"].as<const char *>();
    state.toUpperCase();
    const bool validState = state == "ON" || state == "OFF";
    const bool sent = validState && publishPumpCommand(state);
    StaticJsonDocument<128> result;
    result["ok"] = sent;
    if (!sent) result["error"] = !validState ? "state must be ON or OFF" : "MQTT broker not connected";
    String body;
    serializeJson(result, body);
    webServer.send(sent ? 202 : (!validState ? 400 : 503), "application/json", body);
  });
}

void connectLocalMqtt() {
  if (localMqtt.connected() || millis() - lastMqttAttempt < MQTT_RETRY_MS) return;
  lastMqttAttempt = millis();
  const String clientId = "node-hub-" + WiFi.macAddress();
  if (!localMqtt.connect(clientId.c_str(), AVAILABILITY_TOPIC, 1, true, "offline")) {
    Serial.printf("Local MQTT connect failed, state=%d\n", localMqtt.state());
    return;
  }
  localMqtt.publish(AVAILABILITY_TOPIC, "online", true);
  localMqtt.subscribe(PUMP_STATE_TOPIC);
  localMqtt.subscribe(RELAY_STATE_TOPIC);
  Serial.printf("Local MQTT connected to %s:%d\n", MQTT_BROKER_HOST, MQTT_BROKER_PORT);
}

void connectCoreIot() {
  if (tb.connected()) return;
  if (millis() - lastTbAttempt < TB_RETRY_MS) return;
  lastTbAttempt = millis();
  if (!tb.connect(COREIOT_HOST, COREIOT_DEVICE_TOKEN, COREIOT_PORT)) {
    Serial.println("CoreIOT MQTT connect failed");
    return;
  }
  firmwareInfoSent = false;
  otaRequestStarted = false;
  Serial.println("CoreIOT MQTT connected");
}

void otaFinished(const bool &success) {
  if (success) {
    Serial.println("OTA verified; restarting");
    ESP.restart();
  }
  Serial.println("OTA failed; keep running current firmware");
  otaRequestStarted = false;
}

void otaProgress(const size_t &current, const size_t &total) {
  if (total) Serial.printf("OTA %.1f%%\n", 100.0f * current / total);
}

void otaStarting() {
  Serial.println("OTA download starting");
}

void serviceOta() {
  connectCoreIot();
  if (!tb.connected()) return;
  if (!firmwareInfoSent) firmwareInfoSent = ota.Firmware_Send_Info(FW_TITLE, FW_VERSION);
  if (!otaRequestStarted) {
    const OTA_Update_Callback callback(FW_TITLE, FW_VERSION, &updater, &otaFinished, &otaProgress,
                                       &otaStarting, 5, 4096);
    otaRequestStarted = ota.Start_Firmware_Update(callback);
  }
  tb.loop();
}
} // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.printf("%s firmware %s\n", FW_TITLE, FW_VERSION);
  packetQueue = xQueueCreate(8, sizeof(ReceivedPacket));
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(400); Serial.print('.'); }
  Serial.printf("\nWi-Fi %s, channel %u\n", WiFi.localIP().toString().c_str(), WiFi.channel());
  configTime(0, 0, "pool.ntp.org", "time.google.com");

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed; restarting");
    delay(1500);
    ESP.restart();
  }
  esp_now_register_recv_cb(onEspNowReceive);

  localMqtt.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT);
  localMqtt.setCallback(onMqttMessage);
  localMqtt.setBufferSize(512, 512);
  configureWebServer();
  webServer.begin();
  if (MDNS.begin("node-hub")) MDNS.addService("http", "tcp", WEB_PORT);
  Serial.printf("Node hub UI: http://%s/\n", WiFi.localIP().toString().c_str());
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    // Calling reconnect() while a connection attempt is running aborts that attempt,
    // so retry only every WIFI_RETRY_MS (the hub never rejoined after an AP outage).
    static uint32_t lastWifiAttempt = 0;
    if (millis() - lastWifiAttempt >= WIFI_RETRY_MS) {
      lastWifiAttempt = millis();
      Serial.println("Wi-Fi lost; reconnecting");
      WiFi.reconnect();
    }
    delay(100);
    return;
  }
  connectLocalMqtt();
  localMqtt.loop();
  webServer.handleClient();
  serviceOta();

  ReceivedPacket received{};
  while (xQueueReceive(packetQueue, &received, 0) == pdTRUE) {
    latestPacket = received.packet;
    hasPacket = true;
    lastPacketAt = millis();
    publishTelemetry(received.packet);
    Serial.printf("ESP-NOW seq=%u soil=%.1f raw=%u\n", received.packet.seq,
                  received.packet.soil_moisture, received.packet.soil_raw);
  }
  delay(2);
}
