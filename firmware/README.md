# firmware – PlatformIO projects for the three YoloUNO (ESP32-S3) boards

Technology elements: T03, T06, T07, T14 · Report sections: 3.1, 3.2, 3.3, 3.6.3

## Subfolders

| Folder | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| `common/` | Shared definitions included by all three projects | `include/garden_protocol.h`: BLE name and UUIDs, `ble_air_t`, `garden_packet_t`, `static_assert` on their sizes | T03, T06 | T06 packet definition added; BLE definition remains to add |
| `node_ble/` | DHT20 → BLE GATT server | PlatformIO project (see below); library `robtillaart/DHT20 @ ^0.3.1` | T03 | to create |
| `node_garden/` | Soil sensor, BLE client, ESP-NOW sender | PlatformIO project (see below) | T03, T06 | to create |
| `node_hub/` | ESP-NOW receiver, web server, MQTT bridge, OTA | PlatformIO project (see below) | T06, T07, T14 | implemented; board and CoreIOT verification pending |

Every `node_*` project contains:

- `platformio.ini` – `[env:yolo_uno]`, `board = yolo_uno`, `framework = arduino`, `monitor_speed = 115200`, `build_flags = -D ARDUINO_USB_MODE=1 -D ARDUINO_USB_CDC_ON_BOOT=1 -I ../common/include`
- `boards/yolo_uno.json` – byte-identical copy from [nhanksd85/YoloUNO_PlatformIO](https://github.com/nhanksd85/YoloUNO_PlatformIO), the same file in all three projects
- `include/config.example.h` (committed) and `include/config.h` (your copy, ignored by git)
- `include/version.h` – `FW_TITLE`, `FW_VERSION`
- `src/main.cpp`

Packets, UUIDs and names come from [docs/protocol.md](../docs/protocol.md).

## Set up and run

Open `CO3037_Assignment_261.code-workspace` in VS Code with the PlatformIO IDE extension, or use the command line (if `pio` is not on PATH, use `$env:USERPROFILE\.platformio\penv\Scripts\pio.exe`):

```powershell
Copy-Item firmware\node_hub\include\config.example.h firmware\node_hub\include\config.h   # then edit it
pio run -d firmware\node_hub                  # build
pio run -d firmware\node_hub -t upload        # flash
pio device monitor -d firmware\node_hub       # serial log, 115200 baud
```

The build stops with `#error` if `config.h` is missing.

## Must know

- While Wi-Fi or ESP-NOW is active, only **ADC1 (GPIO1–10)** works: the soil sensor is on GPIO1, its power on GPIO5 (on only while reading).
- I2C for the DHT20: SDA GPIO11, SCL GPIO12; call `Wire.begin(11, 12)` before `begin()`, and wait at least 1 s between reads.
- ESP-NOW must use the channel of the access point node_hub is connected to; node_garden scans channels 1–13 when sends keep failing.
- node_hub calls `WiFi.setSleep(false)`: modem sleep drops ESP-NOW packets.
- The BLE client runs on node_garden (it only sends ESP-NOW); BLE and Wi-Fi share one 2.4 GHz radio.
- Pin labels → GPIO are not yet verified on the board; check them before wiring.
- The partition table `default_8MB.csv` has two app slots (app0/app1), needed for OTA.
- Raise `FW_VERSION` for every OTA upload and tag the commit `node-hub-vX.Y.Z` (see [CONTRIBUTING.md](../CONTRIBUTING.md)).
