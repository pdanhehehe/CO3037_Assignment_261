#pragma once

// Copy this file to config.h and fill in your values.
// config.h is listed in .gitignore – never commit real credentials.

// ---------- Wi-Fi ----------
#define WIFI_SSID     "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// ---------- Local MQTT broker (Mosquitto on the gateway PC) ----------
#define LOCAL_MQTT_HOST "192.168.1.10"   // IP address of the gateway PC
#define LOCAL_MQTT_PORT 1883
#define LOCAL_MQTT_USERNAME ""
#define LOCAL_MQTT_PASSWORD ""

// ---------- CoreIOT (direct connection, used for OTA – T14) ----------
#define COREIOT_HOST         "app.coreiot.io"
#define COREIOT_PORT         1883
#define COREIOT_ACCESS_TOKEN "node-hub-device-access-token"
