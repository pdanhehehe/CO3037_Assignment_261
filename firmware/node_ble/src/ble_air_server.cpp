#include "ble_air_server.h"

#include <Arduino.h>
#include <NimBLEDevice.h>

namespace {

NimBLEServer *g_server = nullptr;
NimBLECharacteristic *g_air_char = nullptr;

class GardenServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *) override {
        Serial.println("[BLE] Client connected");
    }

    void onDisconnect(NimBLEServer *) override {
        Serial.println("[BLE] Client disconnected; restarting advertising");
        NimBLEDevice::startAdvertising();
    }
};

}  // namespace

void bleAirServerInit() {
    NimBLEDevice::init(GARDEN_BLE_NAME);

    g_server = NimBLEDevice::createServer();
    g_server->setCallbacks(new GardenServerCallbacks());

    NimBLEService *service = g_server->createService(GARDEN_BLE_SERVICE_UUID);
    g_air_char = service->createCharacteristic(
        GARDEN_BLE_CHAR_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

    const ble_air_t initial{};
    g_air_char->setValue(reinterpret_cast<const uint8_t *>(&initial), sizeof(initial));
    service->start();

    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->addServiceUUID(GARDEN_BLE_SERVICE_UUID);
    advertising->setScanResponse(true);
    advertising->start();

    Serial.printf("[BLE] Advertising name=%s service=%s\n",
                  GARDEN_BLE_NAME, GARDEN_BLE_SERVICE_UUID);
}

void bleAirServerPublish(const ble_air_t &packet) {
    if (g_air_char == nullptr || g_server == nullptr) {
        return;
    }
    g_air_char->setValue(reinterpret_cast<const uint8_t *>(&packet), sizeof(packet));
    if (g_server->getConnectedCount() > 0) {
        g_air_char->notify();
    }
}

uint32_t bleAirServerConnectedCount() {
    return (g_server != nullptr) ? static_cast<uint32_t>(g_server->getConnectedCount()) : 0U;
}
