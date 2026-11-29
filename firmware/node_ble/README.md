# node_ble – DHT20 air sensor & BLE GATT server

**Role:** Reads air temperature and humidity from a DHT20 sensor over I2C and advertises/notifies `ble_air_t` over BLE (`garden-ble`) to `node_garden` (T03).

## Stage
- **Current stage (B5):** DHT20 I2C reading and serial smoke test (S5).
- **Next:** BLE GATT server using `NimBLE-Arduino` (B6).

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
- **Offline build check:** `pio run -d firmware\node_ble` downloads `robtillaart/DHT20 @ ^0.3.1` and builds without errors.
- **Smoke test S5:** Monitor serial logs (`115200` baud) every `5 s` for `seq=... temperature=... C humidity=... %RH`.
- **Evidence:** `S5_dht20-log_<yyyymmdd>.png`.
