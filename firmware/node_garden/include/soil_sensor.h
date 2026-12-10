#pragma once

#include <stdint.h>

void soilSensorInit();
uint16_t soilSensorReadRaw();
float soilSensorComputeMoisture(uint16_t raw);
