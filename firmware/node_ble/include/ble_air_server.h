#pragma once

#include <stdint.h>

#include "garden_protocol.h"

void bleAirServerInit();
void bleAirServerPublish(const ble_air_t &packet);
uint32_t bleAirServerConnectedCount();
