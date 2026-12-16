#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

#include "ble_air_server.h"
#include "dht20_sensor.h"
#include "garden_protocol.h"
#include "version.h"

static_assert(BLE_NOTIFY_INTERVAL_MS >= 1000, "DHT20 requires at least 1 s between reads");

namespace {

uint16_t g_seq = 0;

void measureAndPublish() {
    ble_air_t pkt{};
    pkt.version = GARDEN_PROTOCOL_VERSION;
    pkt.seq = ++g_seq;

    float temp = 0.0f;
    float hum = 0.0f;
    int err = 0;
    if (dht20SensorRead(temp, hum, err)) {
        pkt.status = BLE_STATUS_OK;
        pkt.temperature = static_cast<int16_t>(lroundf(temp * 100.0f));
        pkt.humidity = static_cast<uint16_t>(lroundf((hum < 0.0f ? 0.0f : hum) * 100.0f));
        bleAirServerPublish(pkt);
        Serial.printf("seq=%u temperature=%.2f C humidity=%.2f %%RH clients=%lu\n",
                      static_cast<unsigned>(pkt.seq), static_cast<double>(temp),
                      static_cast<double>(hum),
                      static_cast<unsigned long>(bleAirServerConnectedCount()));
    } else {
        pkt.status = BLE_STATUS_DHT20_ERROR;
        pkt.temperature = 0;
        pkt.humidity = 0;
        bleAirServerPublish(pkt);
        Serial.printf("seq=%u DHT20 error=%d status=%u clients=%lu\n",
                      static_cast<unsigned>(pkt.seq), err,
                      static_cast<unsigned>(pkt.status),
                      static_cast<unsigned long>(bleAirServerConnectedCount()));
    }
}

void bleAirTask(void *) {
    vTaskDelay(pdMS_TO_TICKS(1000));  // >= 1 s after DHT20 begin() before first read
    const TickType_t period = pdMS_TO_TICKS(BLE_NOTIFY_INTERVAL_MS);
    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        measureAndPublish();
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

    dht20SensorInit();
    bleAirServerInit();

    Serial.printf("[%s v%s] Ready (notify every %d ms)\n",
                  FW_TITLE, FW_VERSION, BLE_NOTIFY_INTERVAL_MS);

    xTaskCreate(bleAirTask, "BleAirTask", 4096, nullptr, 1, nullptr);
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}

// Arduino-ESP32 3.x releases the Bluetooth controller memory at boot unless the sketch
// reports that it uses Bluetooth; NimBLE-Arduino 1.4 does not, so BLE init crashed.
extern "C" bool btInUse() { return true; }
