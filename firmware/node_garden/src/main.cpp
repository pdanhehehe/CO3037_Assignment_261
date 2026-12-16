#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

#include "ble_air_client.h"
#include "espnow_tx.h"
#include "garden_protocol.h"
#include "global.h"
#include "soil_sensor.h"
#include "version.h"

namespace {

uint16_t g_seq = 0;

void sampleAndSend() {
    const uint16_t raw = soilSensorReadRaw();
    const float moisture = soilSensorComputeMoisture(raw);

    float air_temp = NAN;
    float air_hum = NAN;
    uint16_t ble_seq = 0;
    uint8_t ble_connected = 0;
    bleAirClientGetFresh(air_temp, air_hum, ble_seq, ble_connected);

    garden_packet_t pkt{};
    pkt.version = GARDEN_PROTOCOL_VERSION;
    pkt.node_id = GARDEN_NODE_ID_GARDEN;
    pkt.seq = ++g_seq;
    pkt.soil_moisture = moisture;
    pkt.soil_raw = raw;
    pkt.air_temperature = air_temp;
    pkt.air_humidity = air_hum;
    pkt.ble_seq = ble_seq;
    pkt.ble_connected = ble_connected;

    espNowTxSend(pkt);
    Serial.printf("[node_garden] ble_connected=%u ble_seq=%u air_temp=%.2f air_hum=%.2f\n",
                  static_cast<unsigned>(pkt.ble_connected),
                  static_cast<unsigned>(pkt.ble_seq),
                  static_cast<double>(pkt.air_temperature),
                  static_cast<double>(pkt.air_humidity));
}

void gardenTxTask(void *) {
    const TickType_t period = pdMS_TO_TICKS(SAMPLE_INTERVAL_MS);
    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        sampleAndSend();
        vTaskDelayUntil(&last_wake, period);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    const unsigned long serial_wait_start = millis();
    while (!Serial && (millis() - serial_wait_start < 1500)) {
        delay(10);
    }

    if (!initSharedBleState()) {
        Serial.println("[node_garden] Failed to create BLE mutex");
        return;
    }

    soilSensorInit();

    const uint8_t hub_mac[6] = HUB_MAC_ADDRESS;
    const bool espnow_ok = espNowTxInit(hub_mac, ESPNOW_CHANNEL);

    Serial.printf("[%s v%s] MAC=%s espnow=%s\n",
                  FW_TITLE, FW_VERSION, WiFi.macAddress().c_str(),
                  espnow_ok ? "OK" : "FAIL");

    bleAirClientStart();

    if (!espnow_ok) {
        Serial.println("[node_garden] Halting TX task due to ESP-NOW init failure");
        return;
    }

    xTaskCreate(gardenTxTask, "GardenTX", 4096, nullptr, 1, nullptr);
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}

// Arduino-ESP32 3.x releases the Bluetooth controller memory at boot unless the sketch
// reports that it uses Bluetooth; NimBLE-Arduino 1.4 does not, so BLE init crashed.
extern "C" bool btInUse() { return true; }
