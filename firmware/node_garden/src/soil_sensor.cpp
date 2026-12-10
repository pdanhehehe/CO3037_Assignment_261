#include "soil_sensor.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

void soilSensorInit() {
    if (SOIL_POWER_PIN >= 0) {
        pinMode(SOIL_POWER_PIN, OUTPUT);
        digitalWrite(SOIL_POWER_PIN, LOW);
    }
    pinMode(SOIL_ADC_PIN, INPUT);
    analogReadResolution(12);
}

uint16_t soilSensorReadRaw() {
    if (SOIL_POWER_PIN >= 0) {
        digitalWrite(SOIL_POWER_PIN, HIGH);
        vTaskDelay(pdMS_TO_TICKS(SOIL_SETTLE_MS));
    }

    const int count = (SOIL_SAMPLES > 0) ? SOIL_SAMPLES : 1;
    uint32_t sum = 0;
    for (int i = 0; i < count; ++i) {
        sum += static_cast<uint32_t>(analogRead(SOIL_ADC_PIN));
        if (i + 1 < count) {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }

    if (SOIL_POWER_PIN >= 0) {
        digitalWrite(SOIL_POWER_PIN, LOW);
    }

    return static_cast<uint16_t>(sum / static_cast<uint32_t>(count));
}

float soilSensorComputeMoisture(uint16_t raw) {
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
