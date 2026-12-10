#include "global.h"

SemaphoreHandle_t xBleMutex = nullptr;
SharedBleAir g_ble_air = {{}, 0, false, false};

bool initSharedBleState() {
    if (xBleMutex == nullptr) {
        xBleMutex = xSemaphoreCreateMutex();
    }
    return xBleMutex != nullptr;
}
