# Smart Mini Garden on CoreIOT

Course project for **CO3037 – Internet of Things**, Ho Chi Minh City University of Technology (HCMUT), semester 261.

| Item | Value |
|---|---|
| Instructor | Dr. Nguyễn Hòa Hưng |
| Class – Group | `CC02` – `2452183_2452092_2452020` |
| Report | `CC02_2452183_2452092_2452020_IoTReport.pdf` |
| Demo video | [10 clips, one per element group (Google Drive)](https://drive.google.com/drive/folders/108ec3-Hm3TuqNAZkKET8uoTZezNynXfk) |
| CoreIOT dashboard | [Garden (public)](https://app.coreiot.io/dashboard/9732a100-f227-11f1-8f3c-9d5fb269b645?publicId=613ec6f0-d265-11f1-9298-f795494fee72) |
| Repository | https://github.com/pdanhehehe/CO3037_Assignment_261 |

| No. | Full name | Student ID | GitHub | Main parts |
|---|---|---|---|---|
| 1 | Trịnh Nguyễn Phương Danh | `2452183` | `pdanhehehe` | IoT Gateway (T08), CoreIOT gateway sync (T15), device profiles and dashboard (T11), RuleChain watering (T12), Discord alerts (T13); protocol, diagrams, hardware integration |
| 2 | Trần Nam Anh | `2452092` | `NAdaRMT` | shared firmware definitions, node_ble (T03), node_garden (T03, T06 sender), Tasmota relay board, AI on the gateway (T09) |
| 3 | Nguyễn Thành Trường An | `2452020` | `2452020NguyenThanhTruongAn` | node_hub (T06 receiver, T07 web server, T14 OTA), local web UI (T10), virtual assistant (N01), measurement tools |

## Overview

A small garden bed is monitored and watered automatically. A soil moisture node and an air temperature/humidity node send readings over BLE and ESP-NOW to a hub board, which forwards them over Wi-Fi/MQTT to a local IoT gateway on a PC. The gateway (ThingsBoard IoT Gateway) synchronizes all devices with the CoreIOT platform, where a dashboard, a RuleChain for automatic watering and Discord alerts run. A Tasmota relay board switches the pump. The gateway PC also hosts a local web UI, an AI event detector and an LLM assistant, so the garden can be monitored and controlled without Internet access. The hub also connects directly to CoreIOT for OTA firmware updates.

```
 node_ble ──BLE──► node_garden ──ESP-NOW──► node_hub ──────────── MQTT (OTA) ──────────────┐
 (DHT20)           (soil sensor)             │                                             │
                                             │ Wi-Fi / MQTT                                ▼
                                             ▼                                    ┌─────────────────┐
 relay board ◄──MQTT──► Mosquitto ◄──► ThingsBoard IoT Gateway ◄──MQTT Gateway──► │     CoreIOT     │
 (Tasmota: pump)        (gateway PC)    web UI · AI · assistant        API        │ dashboard, rules│
                                                                                  │ Discord, OTA    │
                                                                                  └─────────────────┘
```

Names, packets, topics and RPC methods are defined in [docs/protocol.md](docs/protocol.md).

## Technology elements

Status: ⬜ not started · 🟨 implemented, not yet working or not yet tested on the real devices · ✅ tested on the real devices on 16/12/2026, evidence in [`docs/evidence/`](docs/evidence/) (files ending in `_20261216`)

| ID | Element | Where | Priority | Status | Evidence |
|---|---|---|---|---|---|
| T06 | ESP-NOW communication | `firmware/node_garden` → `firmware/node_hub` | Core | ✅ | `T06_espnow-real` |
| T08 | IoT Gateway on the PC | `gateway/mosquitto`, `gateway/tb-gateway` | Core | ✅ | `T08_T11_dashboard-switch-real` |
| T10 | Local monitoring and control UI | `gateway/web` | Core | ✅ | `T10_web-offline-real` |
| T11 | CoreIOT template and dashboard | `coreiot/` | Core | ✅ | `T11_dashboard-real` |
| T12 | RuleChain: automatic watering | `coreiot/` | Core | ✅ | `T12_auto-watering-real` |
| T13 | Threshold alerts via Discord | `coreiot/` | Core | ✅ | `T13_discord-alert-real`, `T13_alert-real` |
| T15 | CoreIOT gateway synchronized with the local gateway | `gateway/tb-gateway`, `coreiot/` | Core | ✅ | `T15_inactive-real`, `T15_active-again-real` |
| T14 | OTA firmware update through CoreIOT | `firmware/node_hub`, `coreiot/` | Backup | ✅ | `T14_ota-updated-real`, `T14_ota-real` |
| T07 | Web server on the device | `firmware/node_hub` | Backup | ✅ | `T07_node-hub-page-real` |
| T09 | AI on the gateway (event detection) | `gateway/ai` | Backup | ✅ | `T09_ai-events-real` |
| T03 | Sensor reaches another device over BLE | `firmware/node_ble` → `firmware/node_garden` | Extra | ✅ | `T03_ble-dashboard-real`, `T03_ble-real` |
| N01 | LLM virtual assistant | `gateway/assistant` | Extra | ✅ | `N01_assistant-real` |

### Demo videos

One clip per element group, recorded on the real devices on 17/12/2026 ([folder](https://drive.google.com/drive/folders/108ec3-Hm3TuqNAZkKET8uoTZezNynXfk)).

| Clip | Elements |
|---|---|
| [1-Introduction](https://drive.google.com/file/d/1MF6u-YOrNFr5v3hbic7YSfBGx_ONNE-R/view) | system overview |
| [2-T03_T06](https://drive.google.com/file/d/1nDg-jr-aR49NDNjAX4o4g4DL3CHvxZ4p/view) | T03, T06 |
| [3-T08_T11](https://drive.google.com/file/d/1cUKoUZNvnI1aoxzh8aKuihFoJkso2rFC/view) | T08, T11 |
| [4-T15](https://drive.google.com/file/d/1oqxsovnc0HAcrOcWwpoSIvWMMsFbyVRB/view) | T15 |
| [5-T12_T13](https://drive.google.com/file/d/16lThMxflrwMn3vbzrVjDO6R1d2torUY1/view) | T12, T13 |
| [6-T07](https://drive.google.com/file/d/1NfFHqBMKPLOV3oGehnwoHb1xC-PhBZGB/view) | T07 |
| [7-T10](https://drive.google.com/file/d/1VwTzRSbKAnuB5bEUYKWMJ46cn3aqBvPP/view) | T10 |
| [8-T09](https://drive.google.com/file/d/17pmJy8ehfhIBwxSCBlat-D_87CQ6qobt/view) | T09 |
| [9-T14](https://drive.google.com/file/d/1rOR0hrkOANtUOEbVe5RayUN8UStn3E0r/view) | T14 |
| [10-N01](https://drive.google.com/file/d/1mG4xoPbiJLmWqfTv6nI_j31P81s_EJr2/view) | N01 |

## 6.1. Repository Link and Directory Structure

Repository: https://github.com/pdanhehehe/CO3037_Assignment_261

```
CO3037_Assignment_261/
├── firmware/      PlatformIO projects for the YoloUNO (ESP32-S3) boards
│   ├── common/        shared BLE / ESP-NOW definitions
│   ├── node_ble/      DHT20 → BLE GATT server
│   ├── node_garden/   soil sensor, BLE client, ESP-NOW sender
│   └── node_hub/      ESP-NOW receiver, web server, MQTT bridge, OTA
├── gateway/       software on the gateway PC
│   ├── mosquitto/     local MQTT broker configuration
│   ├── tb-gateway/    ThingsBoard IoT Gateway configuration
│   ├── ai/            event detection service
│   ├── web/           local monitoring and control UI
│   └── assistant/     LLM assistant
├── tasmota/       relay board template and setup commands
├── coreiot/       exported dashboards, rule chains, device profiles
├── docs/          protocol, evidence, diagrams
└── tools/         measurement scripts and results
```

Each folder has its own `README.md` with details: [firmware](firmware/README.md) · [gateway](gateway/README.md) · [tasmota](tasmota/README.md) · [coreiot](coreiot/README.md) · [docs](docs/README.md) · [tools](tools/README.md).

## 6.2. Environment Requirements

**Hardware**

| Device | Qty | Role |
|---|---|---|
| YoloUNO (ESP32-S3) | 3 | node_ble, node_garden, node_hub |
| YD-ESP32-C3-4IN4OUT relay board | 1 | pump on relay 1 (Tasmota) |
| DHT20 sensor (I2C) | 1 | air temperature and humidity |
| Analog soil moisture sensor | 1 | soil moisture |
| 3–6 V mini submersible pump + silicone tube (~7 mm inner diameter) | 1 | watering |
| DC adapter 7–45 V, ≥ 1 A (8.4 V used) | 1 | relay coils (DC jack of the relay board; USB-C powers only its logic) |
| 5 V USB charger + old USB-A cable | 1 | separate pump supply (the board resets if the pump draws from its own USB port) |
| PC on the same 2.4 GHz WPA2-Personal Wi-Fi, with a fixed IP | 1 | gateway |

**Software**

| Software | Version |
|---|---|
| VS Code + PlatformIO IDE extension | latest |
| Python | ≥ 3.10 |
| Eclipse Mosquitto | 2.x |
| ThingsBoard IoT Gateway | 3.8.6 |
| Tasmota (ESP32-C3 build) | 16.0.0 |
| MQTT Explorer, nRF Connect (testing) | latest |

A CoreIOT account at [app.coreiot.io](https://app.coreiot.io) is required.

## 6.3. Installation and Configuration

Commands are for Windows PowerShell, run from the repository root.

1. Clone the repository:
   ```powershell
   git clone https://github.com/pdanhehehe/CO3037_Assignment_261.git
   cd CO3037_Assignment_261
   ```
2. Copy every example file and fill in your own values (the real files are ignored by git):
   ```powershell
   Copy-Item firmware\node_hub\include\config.example.h firmware\node_hub\include\config.h
   Copy-Item firmware\node_garden\include\config.example.h firmware\node_garden\include\config.h
   Copy-Item firmware\node_ble\include\config.example.h firmware\node_ble\include\config.h
   Copy-Item gateway\.env.example gateway\.env
   Copy-Item gateway\tb-gateway\config\tb_gateway.example.json gateway\tb-gateway\config\tb_gateway.json
   ```
3. CoreIOT: create the device `garden-gateway` (tick **Is gateway**) and the device `node-hub`; copy their access tokens into `tb_gateway.json` and `firmware/node_hub/include/config.h`. The sub-devices `garden-node`, `garden-relay` and `garden-ai` are created by the gateway. Import the dashboard and rule chain from `coreiot/` – see [coreiot/README.md](coreiot/README.md).
4. Relay board: flash Tasmota and run the setup commands – see [tasmota/README.md](tasmota/README.md).
5. Gateway PC: install Mosquitto, create the two Python virtual environments and install the packages – see [gateway/README.md](gateway/README.md).

## 6.4. Build, Flash and Run

**Firmware** (if `pio` is not on PATH, use `$env:USERPROFILE\.platformio\penv\Scripts\pio.exe`):
```powershell
pio run -d firmware\node_hub -t upload
pio device monitor -d firmware\node_hub
```
Repeat for `firmware\node_garden` and `firmware\node_ble`.

**Gateway PC** – each service in its own terminal:
```powershell
# 1. Local MQTT broker
& "C:\Program Files\mosquitto\mosquitto.exe" -c gateway\mosquitto\mosquitto.conf -v
# 2. ThingsBoard IoT Gateway (own virtual environment)
cd gateway\tb-gateway; .\.venv\Scripts\Activate.ps1
$env:TB_GW_CONFIG_DIR = "config"; thingsboard-gateway
# 3. Local services (shared virtual environment gateway\.venv)
gateway\.venv\Scripts\python.exe gateway\web\app.py
gateway\.venv\Scripts\python.exe gateway\ai\anomaly_service.py
gateway\.venv\Scripts\python.exe gateway\assistant\assistant.py
```

**Power-on order:** Mosquitto → ThingsBoard IoT Gateway → relay board → node_hub → node_ble → node_garden.

**Check that it works:** the gateway log shows the MQTT connector connected to `127.0.0.1:1883` and the client connected to CoreIOT; `garden-node` and `garden-relay` appear as active devices on CoreIOT with fresh telemetry; switching the pump on the dashboard or the local web UI clicks relay 1 and updates its state.

## Reused components and credits

Updated whenever a component is added.

| Component | Source | License | Used in |
|---|---|---|---|
| YoloUNO PlatformIO board definition | [nhanksd85/YoloUNO_PlatformIO](https://github.com/nhanksd85/YoloUNO_PlatformIO) | no license file (course material) | `firmware/*/boards/yolo_uno.json` |
| Tasmota firmware | [arendst/Tasmota](https://github.com/arendst/Tasmota) | GPL-3.0 | relay board |
| YD-ESP32-C3-4IN4OUT Tasmota template | [templates.blakadder.com](https://templates.blakadder.com) | EPL-2.0 | `tasmota/` |
| ThingsBoard IoT Gateway and its example configuration | [thingsboard/thingsboard-gateway](https://github.com/thingsboard/thingsboard-gateway) | Apache-2.0 | `gateway/tb-gateway/` |
| Eclipse Mosquitto | [mosquitto.org](https://mosquitto.org) | EPL-2.0 / EDL-1.0 | `gateway/mosquitto/` |
| DHT20 library | [RobTillaart/DHT20](https://github.com/RobTillaart/DHT20) | MIT | `firmware/node_ble` |
| NimBLE-Arduino | [h2zero/NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | Apache-2.0 | `firmware/node_ble`, `firmware/node_garden` |
| PubSubClient | [knolleary/pubsubclient](https://github.com/knolleary/pubsubclient) | MIT | `firmware/node_hub` |
| ArduinoJson | [bblanchon/ArduinoJson](https://github.com/bblanchon/ArduinoJson) | MIT | `firmware/node_hub` |
| ThingsBoard Arduino SDK | [thingsboard/thingsboard-client-sdk](https://github.com/thingsboard/thingsboard-client-sdk) | MIT | `firmware/node_hub` (OTA) |

## Use of AI tools

AI tools were used to assist in writing the source code, configuration, documentation and the report. Each member reviewed the AI-assisted work in their own part and is responsible for it. The report appendix contains the same declaration.

## Contributing

Branches, commit messages, issues, pull requests and the secrets policy: see [CONTRIBUTING.md](CONTRIBUTING.md).
