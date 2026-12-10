#pragma once

#include <stdint.h>

#include "garden_protocol.h"

bool espNowTxInit(const uint8_t hub_mac[6], uint8_t initial_channel);
bool espNowTxSend(const garden_packet_t &packet);
uint8_t espNowTxChannel();
