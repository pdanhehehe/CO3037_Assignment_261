# tools – measurement scripts and raw results

Technology elements: T03, T06, T13, T14 (measured) · Report sections: Chapter 4 (4.1, 4.2, 4.3)

## Subfolders

| Folder | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| `measure/` | Measurement scripts | one script per metric, `results/*.csv` with the raw data (committed) | T03, T06, T13, T14 | implemented; measurements pending |

Planned metrics:

| Metric | Source |
|---|---|
| Sensor → dashboard latency | `ts` in telemetry vs. arrival time on CoreIOT |
| Dashboard → relay latency | RPC time vs. `stat/garden_relay/POWER1` |
| ESP-NOW loss | gaps in `seq` |
| BLE link: loss and reconnection time | gaps in `ble_seq`, `ble_connected` |
| Soil sensor stability | `soil_raw` spread at constant moisture |
| OTA update time | node_hub serial log |
| Alert time | threshold crossing vs. Discord message |
| Offline buffering | gateway restart / Internet loss, data gaps on CoreIOT |

## Set up and run

Scripts use the shared environment `gateway\.venv`:

```powershell
gateway\.venv\Scripts\python.exe tools\measure\<script>.py
```

## Must know

- Repeat each measurement several times and report mean, min and max (report Chapter 4).
- Commit the raw CSV files; name them `<metric>_<yyyymmdd>.csv`.
- Write the test conditions (distance, Wi-Fi, number of devices) in the CSV header or next to it.
