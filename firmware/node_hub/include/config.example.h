#pragma once

// Copy to config.h and fill in locally. config.h is ignored by Git.
#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASSWORD "your-wifi-password"

#define MQTT_BROKER_HOST "192.168.1.10" // Gateway PC address
#define MQTT_BROKER_PORT 1883

// CoreIOT ThingsBoard MQTT endpoint and node-hub device access token.
#define COREIOT_HOST "app.coreiot.io"
#define COREIOT_PORT 1883
#define COREIOT_DEVICE_TOKEN "replace-with-node-hub-token"

// Optional unicast destination MAC of node_garden. Leave empty to accept any
// sender with a valid version and node id (useful while commissioning).
#define NODE_GARDEN_MAC ""
