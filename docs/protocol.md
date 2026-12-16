# Protocol – single source of truth

Used by: `firmware/common/include/garden_protocol.h`, `gateway/tb-gateway/config/mqtt.json`, `gateway/ai`, `gateway/web`, `gateway/assistant`, `tasmota/`, `coreiot/`.

## 1. Devices

| Device (firmware / hardware) | CoreIOT device | Connection to CoreIOT | Access token in |
|---|---|---|---|
| ThingsBoard IoT Gateway on the PC | `garden-gateway` (**Is gateway**) | direct, MQTT | `gateway/tb-gateway/config/tb_gateway.json` |
| node_garden + node_ble (via node_hub) | `garden-node` | sub-device of `garden-gateway` | – |
| relay board (Tasmota) | `garden-relay` | sub-device of `garden-gateway` | – |
| AI service on the PC | `garden-ai` | sub-device of `garden-gateway` | – |
| node_hub | `node-hub` | direct, MQTT (OTA only) | `firmware/node_hub/include/config.h` |

- Sub-devices are created by the gateway when their first message arrives.
- node_ble has no CoreIOT device: its readings arrive inside `garden-node` telemetry.

### Data keys on CoreIOT

| Device | Telemetry (type, unit) | Attributes |
|---|---|---|
| `garden-node` | `seq` (integer), `soil_moisture` (double, %), `soil_raw` (integer, 0–4095), `air_temperature` (double, °C), `air_humidity` (double, %RH), `ble_seq` (integer), `ble_connected` (integer, 0/1) | `node_hub_status` (`online` / `offline`) |
| `garden-relay` | `pump` (string, `ON` / `OFF`), `uptime_s` (integer, s), `wifi_rssi` (integer, dBm) | `status` (`Online` / `Offline`) |
| `garden-ai` | `type`, `severity`, `message` (string) | – |
| `node-hub` | OTA keys managed by CoreIOT (added with T14) | – |

## 2. BLE link – node_ble → node_garden (T03)

node_ble is the GATT server, node_garden the GATT client.

| Item | Value |
|---|---|
| Advertised name | `garden-ble` |
| Service UUID | `9e41a765-dd00-4e63-b5a1-c0abb85990cf` |
| Characteristic UUID | `305a80fa-427a-4d69-b16f-57a122584b7e` (read + notify) |
| Notify interval | 5 s |

Value `ble_air_t` – packed, little-endian, **8 bytes**:

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `version` | uint8 | `1` |
| 1 | `status` | uint8 | `0` OK, `1` DHT20 error |
| 2 | `seq` | uint16 | incremented on every reading |
| 4 | `temperature` | int16 | 0.01 °C |
| 6 | `humidity` | uint16 | 0.01 %RH |

The client reconnects by itself. Gaps in `seq` are measurement data (BLE loss).

## 3. ESP-NOW packet – node_garden → node_hub (T06)

`garden_packet_t` – packed, little-endian, **21 bytes**, unicast to the MAC of node_hub on the channel of node_hub's access point:

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `version` | uint8 | `1` |
| 1 | `node_id` | uint8 | `1` (node_garden) |
| 2 | `seq` | uint16 | incremented on every packet |
| 4 | `soil_moisture` | float | % (0–100) |
| 8 | `soil_raw` | uint16 | ADC value 0–4095 |
| 10 | `air_temperature` | float | °C, from node_ble |
| 14 | `air_humidity` | float | %RH, from node_ble |
| 18 | `ble_seq` | uint16 | last `seq` received over BLE |
| 20 | `ble_connected` | uint8 | `1` if the BLE link is up |

A missing value is sent as `NAN` in this binary packet only. In every JSON payload (MQTT, HTTP) a missing value is omitted, never `NaN`: `NaN` is not valid JSON and CoreIOT stores it as the string `nan`. Gaps in `seq` are measurement data (ESP-NOW loss).

## 4. Local MQTT topics

Broker: Mosquitto on the gateway PC, port 1883.

| Topic | Publisher | Payload | Retained | CoreIOT (through `mqtt.json`) |
|---|---|---|---|---|
| `garden/node_garden/telemetry` | node_hub | JSON, see below | no | `garden-node` telemetry, same keys; message `ts` used (json converter) |
| `garden/node_hub/availability` | node_hub (LWT) | `online` / `offline` | yes | `garden-node` attribute `node_hub_status` (bytes converter) |
| `cmnd/garden_relay/POWER1` | gateway RPC, web UI (T10), node_hub web page (T07), assistant | `ON` / `OFF` / `TOGGLE`, `true` / `false` | no | – |
| `stat/garden_relay/POWER1` | relay board | `ON` / `OFF` | yes (`PowerRetain 1`) | `garden-relay` telemetry `pump` (bytes converter) |
| `tele/garden_relay/STATE` | relay board | Tasmota JSON, every 60 s | no | `garden-relay` telemetry `pump` (`POWER1`), `uptime_s` (`UptimeSec`), `wifi_rssi` (`Wifi.Signal`, dBm) |
| `tele/garden_relay/LWT` | relay board | `Online` / `Offline` | yes | `garden-relay` attribute `status` (bytes converter) |
| `garden/ai/events` | AI service | JSON `{"ts", "type", "severity", "message"}` | no | `garden-ai` telemetry `type`, `severity`, `message` |

The local web UI (T10) and the node_hub web page (T07) send only `ON` / `OFF`; the web UI receives them through `POST /api/pump` with `{"state": "ON"}`.

Telemetry payload from node_hub (keys whose value is `NAN` are omitted):

```json
{"ts": 1794112066000, "seq": 42, "soil_moisture": 37.5, "soil_raw": 2710,
 "air_temperature": 29.84, "air_humidity": 71.2, "ble_seq": 118, "ble_connected": 1}
```

`ts` is milliseconds since the Unix epoch, from NTP on node_hub.

Gateway connector rules: `connectRequests` and `disconnectRequests` stay empty – a sub-device connects with its first message and is disconnected after 120 s without data (`checkDeviceInactivity`).

## 5. Relays and control ownership

| Relay | Load | Automatic control | Manual control |
|---|---|---|---|
| POWER1 | pump | CoreIOT RuleChain: soil moisture below threshold (T12) | dashboard, web UI, node_hub web page, assistant, button KEY1 |
| POWER2–4 | spare (nothing connected) | – | – |

`PulseTime1 115` on the relay board switches the pump off after 15 s whatever the sender: it is the hardware failsafe and stays on.

## 6. RPC – CoreIOT → `garden-relay`

Two-way RPC, handled by the gateway MQTT connector:

| Method (filter) | Publishes to | Payload | Reply (timeout 5 s) |
|---|---|---|---|
| `setPump` (`^setPump$`) | `cmnd/garden_relay/POWER1` | `${params}` | Tasmota's `stat/garden_relay/RESULT`, e.g. `{"POWER1":"ON"}` |

Example request: `{"method": "setPump", "params": true}` → payload `true` on `cmnd/garden_relay/POWER1`.

`params` must be a JSON boolean (`true` / `false`): a string `"true"` is published with its quotes and Tasmota ignores it. The dashboard switch reads the actual state back from the `pump` telemetry.

The reply topic is `stat/garden_relay/RESULT`, not `stat/garden_relay/POWER1`: a topic that has a telemetry mapping is always handled as telemetry, so the gateway would never see the reply, and it unsubscribes from the reply topic when an RPC times out.

## 7. Open decisions

| Topic | Current proposal | Status |
|---|---|---|
| Soil sensor calibration | `SOIL_RAW_DRY 3500`, `SOIL_RAW_WET 1400`, measured on the real sensor | open |
| Sampling intervals | node_garden 10 s, node_ble 5 s | decided |
| Telemetry `ts` before NTP sync | omit `ts`; the gateway then uses the arrival time | decided |
| Broker password | none during development; if enabled, never written into the committed `mqtt.json` | open |
| Shared attributes for T15 | moisture threshold, pump run time | open |
| N01 LLM provider | Gemini API or Ollama | open |
| N01 chat channel | web UI or Telegram | open |
