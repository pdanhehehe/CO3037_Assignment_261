#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdint.h>

#include "garden_protocol.h"

struct SharedBleAir {
    ble_air_t data;
    uint32_t last_rx_ms;
    bool has_data;
    bool connected;
};

extern SemaphoreHandle_t xBleMutex;
extern SharedBleAir g_ble_air;

bool initSharedBleState();
