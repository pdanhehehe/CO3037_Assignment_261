#pragma once

#include <stdint.h>

// Shared protocol definitions for Smart Mini Garden (docs/protocol.md).
// Both ble_air_t and garden_packet_t are packed, little-endian wire structs.

#define GARDEN_BLE_NAME "garden-ble"
#define GARDEN_BLE_SERVICE_UUID "9e41a765-dd00-4e63-b5a1-c0abb85990cf"
#define GARDEN_BLE_CHAR_UUID "305a80fa-427a-4d69-b16f-57a122584b7e"

#define GARDEN_PROTOCOL_VERSION 1
#define GARDEN_NODE_ID_GARDEN 1

#define BLE_STATUS_OK 0
#define BLE_STATUS_DHT20_ERROR 1

// BLE GATT payload sent by node_ble -> node_garden (8 bytes, little-endian).
typedef struct __attribute__((packed)) {
    uint8_t version;      // Protocol version (GARDEN_PROTOCOL_VERSION)
    uint8_t status;       // Sensor status (BLE_STATUS_OK or BLE_STATUS_DHT20_ERROR)
    uint16_t seq;         // Incrementing sequence number per reading (loss detection)
    int16_t temperature;  // Air temperature in 0.01 deg C (e.g. 2984 = 29.84 deg C)
    uint16_t humidity;    // Air relative humidity in 0.01 %RH (e.g. 7120 = 71.20 %RH)
} ble_air_t;

// ESP-NOW packet sent by node_garden -> node_hub (21 bytes, little-endian).
typedef struct __attribute__((packed)) {
    uint8_t version;         // Protocol version (GARDEN_PROTOCOL_VERSION)
    uint8_t node_id;         // Sender node identifier (GARDEN_NODE_ID_GARDEN)
    uint16_t seq;            // Incrementing sequence number per packet (loss detection)
    float soil_moisture;     // Calibrated soil moisture in % (0.0-100.0; NAN if missing)
    uint16_t soil_raw;       // Raw 12-bit ADC reading (0-4095)
    float air_temperature;   // Air temperature in deg C from node_ble (NAN if missing)
    float air_humidity;      // Air relative humidity in %RH from node_ble (NAN if missing)
    uint16_t ble_seq;        // Last ble_air_t.seq received over BLE (0 if none)
    uint8_t ble_connected;   // 1 if BLE link is up and reading is fresh, else 0
} garden_packet_t;

#ifdef __cplusplus
static_assert(sizeof(ble_air_t) == 8, "ble_air_t must be exactly 8 bytes");
static_assert(sizeof(garden_packet_t) == 21, "garden_packet_t must be exactly 21 bytes");
#else
_Static_assert(sizeof(ble_air_t) == 8, "ble_air_t must be exactly 8 bytes");
_Static_assert(sizeof(garden_packet_t) == 21, "garden_packet_t must be exactly 21 bytes");
#endif
