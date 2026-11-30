# node_hub - YoloUNO #2

`node_hub` receives the shared `garden_packet_t` ESP-NOW packet, publishes it to
the local Mosquitto broker, serves an on-device status page, and listens for
CoreIOT OTA updates. It uses the packet definition in
`firmware/common/include/garden_protocol.h`; keep that file and
`docs/protocol.md` aligned.

## Configure and flash

1. Copy `include/config.example.h` to `include/config.h`.
2. Set Wi-Fi credentials, the gateway PC's LAN IP, optional local MQTT
   credentials, and the `node-hub` CoreIOT device token. `config.h` is ignored
   by Git and must never be committed.
3. Build and upload with PlatformIO:

   ```bash
   pio run -e yolo_uno
   pio run -e yolo_uno -t upload
   pio device monitor -b 115200
   ```

The serial log prints the STA MAC, access point channel, RSSI, received packet
sequence and loss count, MQTT state, and OTA progress. Send the MAC and channel
to the `node_garden` owner; both ESP-NOW devices must use the router's channel.

## Local services

- The web page is at `http://<node_hub-IP>/` on the same Wi-Fi network.
- `GET /api/status` returns the latest packet, packet age, loss counters, MQTT
  status, uptime, and firmware version.
- `POST /api/pump` accepts `{"state":"ON"}` or `{"state":"OFF"}` and
  publishes only to `cmnd/garden_relay/POWER1` on the local broker.
- Telemetry is published to `garden/node_garden/telemetry`. Missing `NAN`
  sensor readings are omitted. The `ts` field is omitted until NTP is valid.
- Local broker availability uses retained `garden/node_hub/availability`
  messages (`online` plus the `offline` Last Will).

## OTA (T14)

See [`coreiot/ota/README.md`](../../coreiot/ota/README.md) for creating and
assigning a new version. Keep the CoreIOT firmware title equal to `FW_TITLE`,
increment `FW_VERSION`, and preserve the dual-app partition table in
`boards/yolo_uno.json`.

The OTA integration follows the
[ThingsBoard Arduino SDK OTA example](https://github.com/thingsboard/thingsboard-client-sdk/tree/master/examples/0009-esp8266_esp32_process_OTA_MQTT).

## Evidence still requires hardware

Capture the Wi-Fi/ESP-NOW serial output, the page on a phone, the local pump
control, and the before/after OTA logs during integration with the team's
YoloUNO and relay board. Source code alone does not establish those results.
