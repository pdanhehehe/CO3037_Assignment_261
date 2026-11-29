#pragma once

// Copy this file to include/config.h and fill in your local values.
// Never commit include/config.h.

// STA MAC address and Wi-Fi channel of node_hub (provided by C1)
#define HUB_MAC_ADDRESS {0x00, 0x00, 0x00, 0x00, 0x00, 0x00}
#define ESPNOW_CHANNEL 1

// Analog soil moisture sensor pins (ADC1 GPIO1-10 required while Wi-Fi/ESP-NOW runs)
#define SOIL_ADC_PIN 1
#define SOIL_POWER_PIN 5          // -1 if sensor VCC is wired continuously
#define SOIL_SETTLE_MS 200
#define SOIL_SAMPLES 10

// Two-point linear calibration (update after measuring dry air vs water)
#define SOIL_RAW_DRY 3500
#define SOIL_RAW_WET 1400

// Timing intervals (milliseconds)
#define BLE_RECONNECT_INTERVAL_MS 5000
#define SAMPLE_INTERVAL_MS 10000
