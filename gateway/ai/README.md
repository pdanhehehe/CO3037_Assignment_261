# gateway/ai – event detection service (Element T09)

Detects abnormal garden conditions from local MQTT telemetry and relay state, then publishes structured alerts to `garden/ai/events` so `tb-gateway` forwards them to CoreIOT device `garden-ai`.

## Setup

Install into the shared gateway virtual environment (`gateway\.venv` — **never** into `gateway\tb-gateway\.venv`, which has a conflicting `paho` package):

```powershell
py -m venv gateway\.venv
gateway\.venv\Scripts\pip.exe install -r gateway\ai\requirements.txt
```

Configuration is read from `gateway/.env` (optional during local testing; falls back to `127.0.0.1:1883` if missing):

- `MQTT_HOST` (default `127.0.0.1`), `MQTT_PORT` (default `1883`)
- `MQTT_USERNAME`, `MQTT_PASSWORD` (optional)

## Detected Events & Thresholds

| `type` | `severity` | Trigger Condition |
|---|---|---|
| `pump_no_effect` | `warning` | `stat/garden_relay/POWER1` transitions `ON` → `OFF` and after `60 s` `soil_moisture` gained `< 3.0` percentage points |
| `sensor_fault` | `critical` | `soil_raw <= 50` or `>= 4050`, OR no telemetry for `> 60 s`, OR identical `soil_raw` for `30` consecutive samples |
| `anomaly` | `warning` | `IsolationForest` (`decision_function < -0.05`) or rolling `30`-sample `z-score > 3.0` |

Duplicate events of the same `type` are suppressed for `300 s` (5 minutes).

### AI Model Details
- **Algorithm:** `StandardScaler` + `scikit-learn` `IsolationForest` (`contamination=0.02`).
- **Features:** `[soil_moisture, air_temperature, air_humidity]` (falls back to `[soil_moisture]` when BLE air fields are omitted).
- **Training data:** Uses baseline normal operating distributions (`soil_moisture` 25–80 %, `air_temperature` ~28.5±3 °C clipped 19–37 °C, `air_humidity` 40–90 %RH) on startup, or a custom model trained on real collected garden CSV:
  ```powershell
  gateway\.venv\Scripts\python.exe gateway\ai\anomaly_service.py --train tools\measure\results\normal_telemetry.csv
  ```

## Run and Test Offline (No Hardware Required)

If `mosquitto.exe` is not already on your Windows `PATH`, add your Mosquitto folder once in each PowerShell window (adjust if installed elsewhere, e.g. `C:\Program Files\mosquitto`):

```powershell
$env:Path += ";D:\Programs\Mosquitto"
```

Terminal 1 — start local Mosquitto:
```powershell
mosquitto.exe -c gateway\mosquitto\mosquitto.conf -v
```

Terminal 2 — start the AI service:
```powershell
gateway\.venv\Scripts\python.exe gateway\ai\anomaly_service.py
```

Terminal 3 — listen to AI output events:
```powershell
mosquitto_sub.exe -h 127.0.0.1 -t "garden/ai/events" -v
```

Terminal 4 — inject simulated sensor messages:
```powershell
# 1) Trigger sensor_fault (soil_raw=4095)
mosquitto_pub.exe -h 127.0.0.1 -t "garden/node_garden/telemetry" -m '{\"soil_raw\":4095,\"soil_moisture\":0.0}'

# 2) Trigger anomaly (extreme temperature/humidity/moisture combination)
mosquitto_pub.exe -h 127.0.0.1 -t "garden/node_garden/telemetry" -m '{\"soil_raw\":1200,\"soil_moisture\":95.0,\"air_temperature\":48.0,\"air_humidity\":12.0}'
```

*(For fast offline testing of `pump_no_effect` without waiting 60 s, you can pass `$env:AI_PUMP_CHECK_DELAY_S = "5"` before starting `anomaly_service.py`.)*

## Evidence
- `T09_ai-event-mqtt_<yyyymmdd>.png`
- `T09_garden-ai-coreiot_<yyyymmdd>.png`
