# node_garden – soil sensor, BLE client, ESP-NOW sender

**Role:** Reads the analog soil moisture sensor, receives air readings over BLE from `node_ble` (T03), and sends `garden_packet_t` over ESP-NOW to `node_hub` (T06).

## Stage
- **Current stage (B3):** Analog soil sensor reading (`GPIO1` ADC1), power-gating (`GPIO5`), and calibration.
- **Next:** ESP-NOW TX (B4) and BLE GATT client (B6).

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
- **Evidence:** `S4_node-garden-soil-log_<yyyymmdd>.png`, `M_soil-calibration_<yyyymmdd>.csv`.
