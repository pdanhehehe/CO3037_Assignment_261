# CoreIOT OTA Notes (`node-hub`, T14)

Notes for OTA firmware updates of `firmware/node_hub` through CoreIOT (no `.bin` binaries are committed to the repository).

## Firmware Identification & Partitioning

- **CoreIOT device:** `node-hub` (direct MQTT device, profile `default`)
- **Firmware title (`FW_TITLE`):** `node-hub` (defined in `firmware/node_hub/include/version.h`)
- **SDK & updater:** ThingsBoard Arduino SDK `0.15.0` (`OTA_Firmware_Update` + `Espressif_Updater`, 4096-byte chunks, max 5 retries)
- **Partition table:** `firmware/node_hub/default_8MB.csv` (dual OTA slots `app0` / `app1`)

## Release History & Git Tags

| Version | Git tag | Commit | Notes |
|---|---|---|---|
| `1.0.0` | – | `0f46963` | Initial USB-flashed baseline for OTA testing (`T14_ota-real_20261216.txt`) |
| `1.1.0` | `node-hub-v1.1.0` | `62be233` | First CoreIOT OTA package test (`818,368` bytes / `799.2 KB`, SHA-256 verified) |
| `1.2.0` | `node-hub-v1.2.0` | `ba9771a` | Second CoreIOT OTA delivering the 10 s Wi-Fi reconnect retry fix |

## Upload & Verification Steps

1. Set `FW_VERSION` in `firmware/node_hub/include/version.h` and build `.pio/build/yolo_uno/firmware.bin` via `pio run -d firmware/node_hub`.
2. On CoreIOT (`app.coreiot.io`) → **OTA updates**, upload the `.bin` with title `node-hub`, matching `FW_VERSION`, type `Firmware`, device profile `default`, and SHA-256 checksum.
3. Assign the firmware package to device `node-hub` (`target_fw_version`).
4. Confirm in `node_hub` serial output (`115200` baud) that `OTA download starting` → `OTA 25.0%..100.0%` → `OTA verified; restarting` → new `node-hub firmware <FW_VERSION>` is logged, and CoreIOT device telemetry reports `current_fw_title: node-hub`, matching `current_fw_version`, and `fw_state: UPDATED`.

## Recorded Evidence

- Serial & timing log (`1.0.0 → 1.1.0` in 45 s; `1.1.0 → 1.2.0`): [`docs/evidence/T14_ota-real_20261216.txt`](../../docs/evidence/T14_ota-real_20261216.txt)
- CoreIOT `UPDATED` screenshot: [`docs/evidence/T14_ota-updated-real_20261216.png`](../../docs/evidence/T14_ota-updated-real_20261216.png)