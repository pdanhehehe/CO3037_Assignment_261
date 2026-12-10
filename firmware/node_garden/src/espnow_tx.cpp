#include "espnow_tx.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <string.h>

#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

namespace {

constexpr uint8_t kFailScanThreshold = 5;
constexpr TickType_t kSendTimeoutTicks = pdMS_TO_TICKS(150);

uint8_t g_hub_mac[6] = {0};
uint8_t g_channel = 1;
uint8_t g_consec_failures = 0;

SemaphoreHandle_t g_send_done_sem = nullptr;
volatile bool g_last_send_ok = false;

void applyWifiChannel(uint8_t ch) {
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);
    g_channel = ch;
}

void handleSendStatus(esp_now_send_status_t status) {
    g_last_send_ok = (status == ESP_NOW_SEND_SUCCESS);
    if (g_send_done_sem != nullptr) {
        xSemaphoreGive(g_send_done_sem);
    }
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onEspNowSent(const wifi_tx_info_t *, esp_now_send_status_t status) {
    handleSendStatus(status);
}
#else
void onEspNowSent(const uint8_t *, esp_now_send_status_t status) {
    handleSendStatus(status);
}
#endif

bool sendOnceAndWait(const garden_packet_t &packet) {
    // Drain any stale token before sending
    xSemaphoreTake(g_send_done_sem, 0);
    g_last_send_ok = false;

    const esp_err_t err = esp_now_send(
        g_hub_mac, reinterpret_cast<const uint8_t *>(&packet), sizeof(packet));
    if (err != ESP_OK) {
        Serial.printf("[ESP-NOW] esp_now_send error=0x%X\n", static_cast<unsigned>(err));
        return false;
    }

    if (xSemaphoreTake(g_send_done_sem, kSendTimeoutTicks) != pdTRUE) {
        return false;
    }
    return g_last_send_ok;
}

bool scanChannels(const garden_packet_t &packet) {
    Serial.printf("[ESP-NOW] %u consecutive failures; scanning channels 1..13...\n",
                  static_cast<unsigned>(g_consec_failures));
    for (uint8_t ch = 1; ch <= 13; ++ch) {
        applyWifiChannel(ch);
        vTaskDelay(pdMS_TO_TICKS(10));
        if (sendOnceAndWait(packet)) {
            g_consec_failures = 0;
            Serial.printf("[ESP-NOW] Locked onto channel=%u\n", static_cast<unsigned>(ch));
            return true;
        }
    }
    return false;
}

}  // namespace

bool espNowTxInit(const uint8_t hub_mac[6], uint8_t initial_channel) {
    memcpy(g_hub_mac, hub_mac, sizeof(g_hub_mac));
    if (g_send_done_sem == nullptr) {
        g_send_done_sem = xSemaphoreCreateBinary();
    }
    if (g_send_done_sem == nullptr) {
        Serial.println("[ESP-NOW] Failed to create semaphore");
        return false;
    }

    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    const uint8_t ch = (initial_channel >= 1 && initial_channel <= 13) ? initial_channel : 1;
    applyWifiChannel(ch);

    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW] esp_now_init failed");
        return false;
    }

    esp_now_register_send_cb(onEspNowSent);

    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, g_hub_mac, sizeof(g_hub_mac));
    peer.channel = 0;  // Follow the active STA channel so channel scanning works seamlessly
    peer.encrypt = false;
    if (esp_now_add_peer(&peer) != ESP_OK) {
        Serial.println("[ESP-NOW] esp_now_add_peer failed");
        return false;
    }

    Serial.printf("[ESP-NOW] Initialized ch=%u peer=%02X:%02X:%02X:%02X:%02X:%02X\n",
                  static_cast<unsigned>(g_channel), g_hub_mac[0], g_hub_mac[1],
                  g_hub_mac[2], g_hub_mac[3], g_hub_mac[4], g_hub_mac[5]);
    return true;
}

bool espNowTxSend(const garden_packet_t &packet) {
    bool ok = sendOnceAndWait(packet);
    if (ok) {
        g_consec_failures = 0;
    } else {
        ++g_consec_failures;
        if (g_consec_failures >= kFailScanThreshold) {
            ok = scanChannels(packet);
        }
    }

    Serial.printf("seq=%u ch=%u status=%s soil_raw=%u soil_moisture=%.1f%%\n",
                  static_cast<unsigned>(packet.seq), static_cast<unsigned>(g_channel),
                  ok ? "OK" : "FAIL", static_cast<unsigned>(packet.soil_raw),
                  static_cast<double>(packet.soil_moisture));
    return ok;
}

uint8_t espNowTxChannel() {
    return g_channel;
}
