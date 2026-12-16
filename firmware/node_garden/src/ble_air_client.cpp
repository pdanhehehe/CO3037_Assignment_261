#include "ble_air_client.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>
#include <string.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

#include "garden_protocol.h"
#include "global.h"

namespace {

constexpr uint32_t kBleStaleTimeoutMs = 15000UL;
constexpr uint32_t kScanDurationSec = 5;

const NimBLEUUID kServiceUuid(GARDEN_BLE_SERVICE_UUID);
const NimBLEUUID kCharUuid(GARDEN_BLE_CHAR_UUID);

NimBLEClient *g_client = nullptr;
volatile bool g_connected = false;

void storeBlePacket(const uint8_t *raw, size_t length) {
    if (length != sizeof(ble_air_t)) {
        Serial.printf("[BLE] Ignored unexpected payload length=%u\n",
                      static_cast<unsigned>(length));
        return;
    }

    ble_air_t pkt{};
    memcpy(&pkt, raw, sizeof(pkt));
    if (pkt.version != GARDEN_PROTOCOL_VERSION) {
        Serial.printf("[BLE] Ignored unsupported version=%u\n",
                      static_cast<unsigned>(pkt.version));
        return;
    }

    if (xBleMutex != nullptr && xSemaphoreTake(xBleMutex, portMAX_DELAY) == pdTRUE) {
        g_ble_air.data = pkt;
        g_ble_air.last_rx_ms = millis();
        g_ble_air.has_data = true;
        g_ble_air.connected = true;
        xSemaphoreGive(xBleMutex);
    }

    Serial.printf("[BLE] rx seq=%u status=%u temp=%.2f C hum=%.2f %%RH\n",
                  static_cast<unsigned>(pkt.seq), static_cast<unsigned>(pkt.status),
                  static_cast<double>(pkt.temperature) / 100.0,
                  static_cast<double>(pkt.humidity) / 100.0);
}

void onBleNotify(NimBLERemoteCharacteristic *, uint8_t *data, size_t length, bool) {
    storeBlePacket(data, length);
}

class GardenClientCallbacks : public NimBLEClientCallbacks {
    void onConnect(NimBLEClient *) override {
        g_connected = true;
        if (xBleMutex != nullptr && xSemaphoreTake(xBleMutex, portMAX_DELAY) == pdTRUE) {
            g_ble_air.connected = true;
            xSemaphoreGive(xBleMutex);
        }
        Serial.println("[BLE] Connected to garden-ble");
    }

    void onDisconnect(NimBLEClient *) override {
        g_connected = false;
        if (xBleMutex != nullptr && xSemaphoreTake(xBleMutex, portMAX_DELAY) == pdTRUE) {
            g_ble_air.connected = false;
            xSemaphoreGive(xBleMutex);
        }
        Serial.println("[BLE] Disconnected from garden-ble");
    }
};

bool connectAndSubscribe(NimBLEAdvertisedDevice &device) {
    if (g_client == nullptr) {
        g_client = NimBLEDevice::createClient();
        g_client->setClientCallbacks(new GardenClientCallbacks(), false);
        g_client->setConnectTimeout(5);
    }

    // Pass the address: NimBLE 1.4 has no connect(const NimBLEAdvertisedDevice *), so a
    // const pointer silently converts to connect(bool) and connects to 00:00:00:00:00:00.
    if (!g_client->connect(device.getAddress())) {
        Serial.println("[BLE] Connect failed");
        return false;
    }

    NimBLERemoteService *service = g_client->getService(kServiceUuid);
    if (service == nullptr) {
        Serial.println("[BLE] Service UUID not found");
        g_client->disconnect();
        return false;
    }

    NimBLERemoteCharacteristic *chr = service->getCharacteristic(kCharUuid);
    if (chr == nullptr) {
        Serial.println("[BLE] Characteristic UUID not found");
        g_client->disconnect();
        return false;
    }

    if (chr->canRead()) {
        const std::string initial = chr->readValue();
        if (initial.size() == sizeof(ble_air_t)) {
            storeBlePacket(reinterpret_cast<const uint8_t *>(initial.data()), initial.size());
        }
    }

    if (chr->canNotify() && !chr->subscribe(true, onBleNotify)) {
        Serial.println("[BLE] Notify subscribe failed");
        g_client->disconnect();
        return false;
    }

    Serial.println("[BLE] Subscribed to air notifications");
    return true;
}

void bleClientTask(void *) {
    NimBLEDevice::init("node-garden-ble");
    NimBLEScan *scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    scan->setInterval(160);
    scan->setWindow(80);

    while (true) {
        if (!g_connected) {
            Serial.println("[BLE] Scanning by Service UUID...");
            NimBLEScanResults results = scan->start(kScanDurationSec, false);
            bool found = false;
            for (int i = 0; i < results.getCount(); ++i) {
                NimBLEAdvertisedDevice dev = results.getDevice(i);
                if (dev.isAdvertisingService(kServiceUuid)) {
                    found = true;
                    connectAndSubscribe(dev);
                    break;
                }
            }
            scan->clearResults();
            if (!found || !g_connected) {
                vTaskDelay(pdMS_TO_TICKS(BLE_RECONNECT_INTERVAL_MS));
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}

}  // namespace

void bleAirClientStart() {
    xTaskCreate(bleClientTask, "BleClient", 4096, nullptr, 1, nullptr);
}

void bleAirClientGetFresh(float &out_temp_c,
                          float &out_hum_pct,
                          uint16_t &out_ble_seq,
                          uint8_t &out_ble_connected) {
    out_temp_c = NAN;
    out_hum_pct = NAN;
    out_ble_seq = 0;
    out_ble_connected = 0;

    if (xBleMutex == nullptr || xSemaphoreTake(xBleMutex, pdMS_TO_TICKS(50)) != pdTRUE) {
        return;
    }

    const uint32_t age_ms = millis() - g_ble_air.last_rx_ms;
    out_ble_seq = g_ble_air.has_data ? g_ble_air.data.seq : 0;

    if (g_ble_air.has_data && age_ms <= kBleStaleTimeoutMs &&
        g_ble_air.data.status == BLE_STATUS_OK) {
        out_temp_c = static_cast<float>(g_ble_air.data.temperature) / 100.0f;
        out_hum_pct = static_cast<float>(g_ble_air.data.humidity) / 100.0f;
        out_ble_connected = 1;
    }

    xSemaphoreGive(xBleMutex);
}
