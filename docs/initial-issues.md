# Initial issues

One issue per task, created from the **Task** template, one assignee, labelled with its element. Tasks are grouped in batches; each batch ends with an integration session on the hardware (held by Danh).

| ID | Batch | Task | Assignee | Label | Done when |
|---|---|---|---|---|---|
| A1 | 1 | Local broker and ThingsBoard IoT Gateway config (S1) | Trịnh Nguyễn Phương Danh | T08 | `garden-node` shows sample telemetry on CoreIOT; RPC `setPump` reaches `cmnd/garden_relay/POWER1` |
| A2 | 1 | Approve protocol v1 | Trịnh Nguyễn Phương Danh | docs | PR approved by all members, DRAFT banner removed |
| A3 | 1 | Initial issues and labels | Trịnh Nguyễn Phương Danh | setup | All tasks below exist as issues with assignee and label |
| B1 | 1 | Shared protocol header `garden_protocol.h` | Trần Nam Anh | T06 | Header builds with `static_assert` sizes 8 and 21; reviewed by Trường An |
| B2 | 1 | Tasmota relay board setup (S2) | Trần Nam Anh | T08 | Pump switched 20–30 times over MQTT without reset; auto-off after 15 s |
| B3 | 1 | node_garden soil sensor and calibration | Trần Nam Anh | T06 | Raw and % printed every 10 s; calibration CSV committed |
| C1 | 1 | node_hub Wi-Fi (S3) | Nguyễn Thành Trường An | T06 | IP, MAC and channel printed; reconnects after router restart |
| A4 | 2 | Device profiles and dashboard | Trịnh Nguyễn Phương Danh | T11 | Dashboard shows live data; pump switch drives relay 1 |
| A5 | 2 | Rule chain: automatic watering | Trịnh Nguyễn Phương Danh | T12 | Low soil moisture starts the pump once per cooldown |
| A6 | 2 | Discord threshold alerts | Trịnh Nguyễn Phương Danh | T13 | Alert received on state change; no token in the export |
| B4 | 2 | node_garden ESP-NOW sender (S4) | Trần Nam Anh | T06 | node_hub receives every `seq`; loss < 5 % over 10 min |
| C2 | 2 | node_hub ESP-NOW receiver (S4) | Nguyễn Thành Trường An | T06 | Valid packets logged with loss counter |
| C3 | 2 | node_hub MQTT bridge | Nguyễn Thành Trường An | T06 | Telemetry JSON every 10 s; LWT online/offline |
| C4 | 2 | Local web UI | Nguyễn Thành Trường An | T10 | State and pump control work with the Internet unplugged |
| A7 | 3 | Gateway synchronization evidence | Trịnh Nguyễn Phương Danh | T15 | Sub-devices, inactivity and remote configuration captured |
| B5 | 3 | node_ble DHT20 reading (S5) | Trần Nam Anh | T03 | Temperature and humidity printed every 5 s |
| B6 | 3 | BLE GATT server and client | Trần Nam Anh | T03 | Air readings reach the dashboard; client reconnects by itself |
| B7 | 3 | AI event detection service | Trần Nam Anh | T09 | `garden-ai` events appear for simulated faults |
| C5 | 3 | node_hub web server | Nguyễn Thành Trường An | T07 | Page with live data and pump button served by node_hub |
| C6 | 3 | node_hub OTA through CoreIOT | Nguyễn Thành Trường An | T14 | Update 1.0.0 → 1.1.0 logged; tag `node-hub-v1.1.0` |
| A8 | 4 | Report diagrams | Trịnh Nguyễn Phương Danh | docs | Figures 2.1, 2.2, 3.1 with editable sources |
| C7 | 4 | LLM assistant | Nguyễn Thành Trường An | N01 | Assistant reads state and starts the pump through tool calls |
| C8 | 4 | Measurements for Chapter 4 | Nguyễn Thành Trường An | docs | Raw CSV for every metric, repeated runs |
| R1 | 5 | Report, demo video, README consistency | all | docs | Report PDF, 5–10 min video, README matches Chapter 6 |

## Labels

`T03` `T06` `T07` `T08` `T09` `T10` `T11` `T12` `T13` `T14` `T15` `N01` `setup` `docs`

## How to create an issue

1. Issues → New issue → template **Task**.
2. Title `<ID> <scope>: <short task description>` (scope as in the commit scopes), e.g. `A1 gateway: local broker and IoT Gateway config (S1)`.
3. Fill in Goal, Done when, Technology element and Evidence from the table above; set the assignee and the label.
4. Close the issue from the pull request that finishes it (`Closes #<n>` in the PR description).
