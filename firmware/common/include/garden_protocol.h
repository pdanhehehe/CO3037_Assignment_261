#pragma once

#include <stdint.h>

// Shared wire format used by node_garden and node_hub (little-endian ESP32s).
static constexpr uint8_t GARDEN_PROTOCOL_VERSION = 1;
static constexpr uint8_t GARDEN_NODE_ID = 1;

struct __attribute__((packed)) garden_packet_t {
  uint8_t version;
  uint8_t node_id;
  uint16_t seq;
  float soil_moisture;
  uint16_t soil_raw;
  float air_temperature;
  float air_humidity;
  uint16_t ble_seq;
  uint8_t ble_connected;
};

static_assert(sizeof(garden_packet_t) == 21, "garden_packet_t wire size changed");
