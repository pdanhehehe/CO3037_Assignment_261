# node_garden – soil sensor, BLE client, ESP-NOW sender

**Role:** Reads the analog soil moisture sensor, receives air readings over BLE from `node_ble` (T03), and sends `garden_packet_t` over ESP-NOW to `node_hub` (T06).

## Stage
- **Current stage (B6 client — T03 + T06):** Analog soil sensor (`soil_sensor`) + NimBLE GATT client (`ble_air_client`, guarded by `xBleMutex` in `global.cpp`) + ESP-NOW sender (`espnow_tx`, 21-byte `garden_packet_t` every `10 s` with channel scan `1..13`).
- **Library:** `h2zero/NimBLE-Arduino @ ^1.4.3`.

## Wiring (Verify Silkscreen Pin Labels on YoloUNO Before Wiring)
| Soil Sensor Pin | YoloUNO Pin | Notes |
|---|---|---|
| `AO` | `GPIO1` (`ADC1`) | Must use `ADC1` (`GPIO1–10`); `ADC2` fails when Wi-Fi/ESP-NOW runs |
| `VCC` | `GPIO5` | Power-gated ON only during sampling (`200 ms` settle) to reduce probe corrosion |
| `GND` | `GND` | Common ground |

## Build and Run
```powershell
Copy-Item firmware\node_garden\include\config.example.h firmware\node_garden\include\config.h
pio run -d firmware\node_garden
pio run -d firmware\node_garden -t upload
pio device monitor -d firmware\node_garden
```

## Test & Calibration
- **Offline build check:** `pio run -d firmware\node_garden` succeeds without errors.
- **Soil calibration:** Temporarily set `SAMPLE_INTERVAL_MS 1000` in `config.h`, record `>= 20` `soil_raw` samples in dry air (`SOIL_RAW_DRY`) and `>= 20` in water (`SOIL_RAW_WET`), save to `tools/measure/results/soil-calibration_<yyyymmdd>.csv`, and update `config.h` + `docs/protocol.md`.
- **ESP-NOW TX (T06):** Put `node_hub`'s STA MAC (`HUB_MAC_ADDRESS`) and router channel (`ESPNOW_CHANNEL`) into `config.h`, flash, and check serial logs (`seq=42 ch=6 status=OK`) + `< 5%` loss over 10 min with `node_hub`.
- **BLE GATT client (T03):** Scans for Service UUID `9e41a765-dd00-4e63-b5a1-c0abb85990cf`, marks `ble_connected=0` (`NAN`) after `> 15 s` without notify/OK status, and auto-reconnects every `BLE_RECONNECT_INTERVAL_MS`.
- **Evidence:** `S4_node-garden-soil-log_<yyyymmdd>.png`, `M_soil-calibration_<yyyymmdd>.csv`, `T06_espnow-tx-log_<yyyymmdd>.png`, `T03_ble-reconnect-log_<yyyymmdd>.png`, `T03_dashboard-air-temp_<yyyymmdd>.png`.
