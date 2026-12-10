# node_ble – DHT20 air sensor & BLE GATT server

**Role:** Reads air temperature and humidity from a DHT20 sensor over I2C and advertises/notifies `ble_air_t` (`8` bytes) over BLE (`garden-ble`) to `node_garden` (T03).

## Stage
- **Current stage (B6 server — T03):** Modular `dht20_sensor` + NimBLE GATT server (`ble_air_server`), advertising name `garden-ble` with `READ | NOTIFY` notifications every `5 s` and automatic re-advertising on disconnect.
- **Libraries:** `robtillaart/DHT20 @ ^0.3.1`, `h2zero/NimBLE-Arduino @ ^1.4.3`.

## Wiring (Verify Silkscreen Pin Labels on YoloUNO Before Wiring)
| DHT20 Pin | YoloUNO Pin | Notes |
|---|---|---|
| `VCC` | `3V3` | Power at 3.3 V |
| `GND` | `GND` | Common ground |
| `SDA` | `GPIO11` | I2C address `0x38` |
| `SCL` | `GPIO12` | Keep `>= 1 s` between reads |

## Build and Run
```powershell
Copy-Item firmware\node_ble\include\config.example.h firmware\node_ble\include\config.h
pio run -d firmware\node_ble
pio run -d firmware\node_ble -t upload
pio device monitor -d firmware\node_ble
```

## Test & Evidence
- **Offline build check:** `pio run -d firmware\node_ble` compiles cleanly.
- **Smoke test S5:** Monitor serial logs (`115200` baud) every `5 s` for `seq=... temperature=... C humidity=... %RH`.
- **BLE GATT server (T03):** Connect from **nRF Connect**, inspect service `9e41a765-dd00-4e63-b5a1-c0abb85990cf` and characteristic `305a80fa-427a-4d69-b16f-57a122584b7e`, enable notifications to verify `8`-byte `ble_air_t` updates.
- **Evidence:** `S5_dht20-log_<yyyymmdd>.png`, `T03_nrf-connect_<yyyymmdd>.png`.
