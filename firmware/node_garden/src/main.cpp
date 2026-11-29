#include <Arduino.h>
#include <WiFi.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

#include "version.h"

namespace {

String g_mac_str;
unsigned long g_last_sample_ms = 0;

uint16_t readSoilRaw() {
    if (SOIL_POWER_PIN >= 0) {
        digitalWrite(SOIL_POWER_PIN, HIGH);
        delay(SOIL_SETTLE_MS);
    }

    const int count = (SOIL_SAMPLES > 0) ? SOIL_SAMPLES : 1;
    uint32_t sum = 0;
    for (int i = 0; i < count; ++i) {
        sum += static_cast<uint32_t>(analogRead(SOIL_ADC_PIN));
        if (i + 1 < count) {
            delay(5);
        }
    }

    if (SOIL_POWER_PIN >= 0) {
        digitalWrite(SOIL_POWER_PIN, LOW);
    }

    return static_cast<uint16_t>(sum / static_cast<uint32_t>(count));
}

float computeSoilMoisture(uint16_t raw) {
    if (SOIL_RAW_DRY == SOIL_RAW_WET) {
        return 0.0f;
    }

    float pct = (static_cast<float>(SOIL_RAW_DRY - static_cast<int32_t>(raw)) /
                 static_cast<float>(SOIL_RAW_DRY - SOIL_RAW_WET)) *
                100.0f;
    if (pct < 0.0f) {
        return 0.0f;
    }
    if (pct > 100.0f) {
        return 100.0f;
    }
    return pct;
}

void logSoilSample() {
    const uint16_t raw = readSoilRaw();
    const float moisture = computeSoilMoisture(raw);
    Serial.printf("MAC=%s soil_raw=%u soil_moisture=%.1f%%\n",
                  g_mac_str.c_str(), raw, moisture);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    const unsigned long serial_wait_start = millis();
    while (!Serial && (millis() - serial_wait_start < 1500)) {
        delay(10);
    }

    if (SOIL_POWER_PIN >= 0) {
        pinMode(SOIL_POWER_PIN, OUTPUT);
        digitalWrite(SOIL_POWER_PIN, LOW);
    }
    pinMode(SOIL_ADC_PIN, INPUT);
    analogReadResolution(12);

    WiFi.mode(WIFI_STA);
    g_mac_str = WiFi.macAddress();

    Serial.printf("[%s v%s] MAC=%s ADC_PIN=%d PWR_PIN=%d\n",
                  FW_TITLE, FW_VERSION, g_mac_str.c_str(), SOIL_ADC_PIN, SOIL_POWER_PIN);

    logSoilSample();
    g_last_sample_ms = millis();
}

void loop() {
    const unsigned long now = millis();
    if (now - g_last_sample_ms >= SAMPLE_INTERVAL_MS) {
        g_last_sample_ms = now;
        logSoilSample();
    }
    delay(20);
}
