#pragma once

// Copy this file to include/config.h before building.
// Never commit include/config.h.

// DHT20 I2C pins (3.3 V supply, I2C address 0x38)
#define DHT20_SDA_PIN 11
#define DHT20_SCL_PIN 12

// Sampling and BLE notify interval in milliseconds (must be >= 1000 ms for DHT20)
#define BLE_NOTIFY_INTERVAL_MS 5000
