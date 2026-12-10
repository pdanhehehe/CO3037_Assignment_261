#pragma once

#include <stdint.h>

void bleAirClientStart();
void bleAirClientGetFresh(float &out_temp_c,
                          float &out_hum_pct,
                          uint16_t &out_ble_seq,
                          uint8_t &out_ble_connected);
