#include <Arduino.h>
#include <Wire.h>
#include <DHT20.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

#include "version.h"

static_assert(BLE_NOTIFY_INTERVAL_MS >= 1000, "DHT20 requires at least 1 s between reads");

namespace {

DHT20 g_dht(&Wire);
uint16_t g_seq = 0;
unsigned long g_last_read_ms = 0;

void readAndLogDht20() {
    ++g_seq;
    const int rc = g_dht.read();
    if (rc == DHT20_OK) {
        const float temp = g_dht.getTemperature();
        const float hum = g_dht.getHumidity();
        Serial.printf("seq=%u temperature=%.2f C humidity=%.2f %%RH\n", g_seq, temp, hum);
    } else {
        const uint8_t status = 1;
        Serial.printf("seq=%u DHT20 error=%d status=%u\n", g_seq, rc, status);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    const unsigned long serial_wait_start = millis();
    while (!Serial && (millis() - serial_wait_start < 1500)) {
        delay(10);
    }

    Wire.begin(DHT20_SDA_PIN, DHT20_SCL_PIN);
    const bool dht_ok = g_dht.begin();

    Serial.printf("[%s v%s] I2C SDA=%d SCL=%d DHT20_init=%s\n",
                  FW_TITLE, FW_VERSION, DHT20_SDA_PIN, DHT20_SCL_PIN,
                  dht_ok ? "OK" : "FAIL");

    delay(1000);  // Wait >= 1 s after init before first DHT20 measurement
    readAndLogDht20();
    g_last_read_ms = millis();
}

void loop() {
    const unsigned long now = millis();
    if (now - g_last_read_ms >= BLE_NOTIFY_INTERVAL_MS) {
        g_last_read_ms = now;
        readAndLogDht20();
    }
    delay(20);
}
