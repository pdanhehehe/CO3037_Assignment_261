# node_hub firmware

Technology elements in this project: **T06 C2/C3, T07, T14**.

The hub joins the configured Wi-Fi network, receives the 21-byte `garden_packet_t` from `node_garden` over ESP-NOW, publishes valid telemetry to the local Mosquitto broker, serves its own pump-control page, and checks CoreIOT for an assigned firmware package.

## Configure

From the repository root in PowerShell:

```powershell
Copy-Item firmware\node_hub\include\config.example.h firmware\node_hub\include\config.h
```

Edit the ignored `config.h` with your Wi-Fi name and password, gateway PC IP, CoreIOT MQTT host, and the `node-hub` device access token. Keep `config.h` local; `.gitignore` excludes it. The default MAC filter is empty. Set `NODE_GARDEN_MAC` to the sender board's MAC to restrict received packets after commissioning.

## Build and first flash

Install PlatformIO Core/IDE, connect the Yolo UNO, then run:

```powershell
pio run -d firmware\node_hub
pio run -d firmware\node_hub -t upload
pio device monitor -d firmware\node_hub
```

The first flash must be over USB. Subsequent compatible firmware versions can be delivered from CoreIOT OTA. Keep each image smaller than the 3 MB OTA app slot.

The serial output prints the hub's local IP. The device page is `http://<node-hub-ip>/` or, when mDNS works on the local network, `http://node-hub.local/`. It shows the latest ESP-NOW readings and sends `ON`/`OFF` to `cmnd/garden_relay/POWER1`. The page reads relay confirmation from `stat/garden_relay/POWER1` or `tele/garden_relay/STATE`.

## CoreIOT OTA setup

1. Create a CoreIOT device named `node-hub` and copy its access token into `config.h`.
2. Build the firmware and use `.pio\build\yolo_uno\firmware.bin` as the OTA package. `FW_TITLE` and `FW_VERSION` are defined in `include/version.h`; the server package must use the same title and a newer version.
3. Create a firmware package in CoreIOT for the ESP32 platform, upload the binary, then assign it to `node-hub`.
4. Keep the hub powered and connected to Wi-Fi. The serial log reports OTA progress; after a successful write it reboots and reports the new version.
5. Raise `FW_VERSION` for each release and tag the corresponding commit as `node-hub-vX.Y.Z`.

This project uses a two-slot partition table (`default_8MB.csv`) for OTA. Test updates on the actual board and confirm the version after reboot before calling T14 complete in the evidence checklist.

## MQTT topics

- `garden/node_garden/telemetry`: valid packet fields as JSON; non-finite sensor values are omitted.
- `garden/node_hub/availability`: retained LWT `online`/`offline`.
- `cmnd/garden_relay/POWER1`: pump commands from the hub page.
- `stat/garden_relay/POWER1`, `tele/garden_relay/STATE`: reported relay state used by the hub page.

The ESP-NOW packet layout is shared in `firmware/common/include/garden_protocol.h` and documented in `docs/protocol.md`. The sender firmware remains the matching peer implementation and must use the same struct, ESP32 radio channel and node ID.
