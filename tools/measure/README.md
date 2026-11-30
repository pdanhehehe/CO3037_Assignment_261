# Measurements (report Chapter 4)

`mqtt_measure.py` saves raw samples under `tools/measure/results/` and prints
mean, minimum, and maximum where latency is available. It records the Wi-Fi,
distance, active-device count, and notes supplied on the command line. Run it
from the repository root while Mosquitto and the relevant devices are active.

## Local MQTT captures

```
# Capture packet sequence gaps from the telemetry stream.
python tools/measure/mqtt_measure.py espnow-loss --count 360 --timeout 3600 --distance-m 5 --wifi-condition "router channel 6" --device-count 3

# Compare node_hub's NTP timestamp with the PC's local MQTT receive time.
python tools/measure/mqtt_measure.py local-mqtt-latency --count 30 --wifi-condition "router channel 6" --device-count 3

# Capture soil_raw every telemetry interval; 180 samples at 10 s is about 30 minutes.
python tools/measure/mqtt_measure.py soil-stability --count 180 --timeout 3600 --notes "same soil, unchanged sensor position"

# Send 20 alternating pump commands and measure until matching POWER1 state arrives.
python tools/measure/mqtt_measure.py pump-latency --trials 20 --wifi-condition "router channel 6" --device-count 3
```
Add `--host`, `--port`, `--username`, and `--password` if the local broker
differs from the defaults. `--output` can select a specific CSV path. Keep the
PC clock synchronized before comparing it with the node's NTP timestamp.

`local-mqtt-latency` is specifically the node-to-local-broker delay. It does
not measure when CoreIOT receives or renders the data. For the report's
sensor-to-CoreIOT/dashboard metric, record the CoreIOT server-side timestamp
for at least 30 matching samples and compare it with telemetry `ts`; document
how that timestamp was obtained. Do not substitute local MQTT time for the
CoreIOT result.

## Other assigned metrics

- **BLE:** run ESP-NOW concurrently; count `ble_seq` gaps and the elapsed time
  from `ble_connected=0` to `1` over at least ten node_ble disconnects.
- **Soil sensor:** hold soil conditions fixed for 30 minutes and capture at
  least 30 `soil_raw` values; separately record dry/wet calibration readings.
- **OTA:** repeat three updates and time assignment-to-CoreIOT `UPDATED` using
  the device log and the CoreIOT status.
- **Alert:** coordinate with the RuleChain owner; capture at least five
  threshold-crossing to Telegram delivery times.
- **Offline buffering:** perform 2-3 Internet/gateway interruption trials and
  compare telemetry timestamps before and after reconnection.

Store the raw values and conditions in separate CSVs. Summarize mean/min/max in
report Chapter 4. No measurements are pre-filled because hardware and service
access are required.
