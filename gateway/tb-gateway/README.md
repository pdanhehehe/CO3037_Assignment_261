# gateway/tb-gateway – ThingsBoard IoT Gateway 3.8.6

Role: subscribes to the local Mosquitto, turns the messages into the CoreIOT sub-devices `garden-node`, `garden-relay`, `garden-ai`, and forwards the `setPump` RPC back to the relay board (T08, T15). Mappings: [docs/protocol.md](../../docs/protocol.md) sections 4 and 6.

| File | Purpose |
|---|---|
| `config/tb_gateway.example.json` | Package default, changed only in: host `app.coreiot.io`, access token placeholder, `checkDeviceInactivity` (120 s), one MQTT connector |
| `config/mqtt.json` | MQTT connector: broker `127.0.0.1:1883`, 6 mappings, RPC `setPump`; fixed `id` |
| `config/logs.json` | Package default logging (writes to `logs/`) |
| `samples/node_garden_telemetry.json` | Test message for S1 (no `ts`, so the arrival time is used) |

## Setup

From the repository root (Python ≥ 3.10; tested with 3.14):

```powershell
py -m venv gateway\tb-gateway\.venv
gateway\tb-gateway\.venv\Scripts\pip.exe install thingsboard-gateway==3.8.6
Copy-Item gateway\tb-gateway\config\tb_gateway.example.json gateway\tb-gateway\config\tb_gateway.json
```

On CoreIOT: Devices → **+** → name `garden-gateway`, tick **Is gateway** → open it → **Copy access token**. Paste it into `config/tb_gateway.json` in place of `GARDEN_GATEWAY_ACCESS_TOKEN` (this file is ignored by git).

## Run

Start Mosquitto first ([../mosquitto/README.md](../mosquitto/README.md)), then:

```powershell
cd gateway\tb-gateway
.\.venv\Scripts\Activate.ps1
$env:TB_GW_CONFIG_DIR = "config"
thingsboard-gateway
```

## Smoke test S1

1. `logs/local_mosquitto_connector.log` shows `Local Mosquitto connected to 127.0.0.1:1883 - successfully` and 6 subscriptions.
2. `logs/tb_connection.log` shows `MQTT client connected to platform app.coreiot.io` with no `Bad user name or password` after it.
3. From the repository root, publish the sample:
   ```powershell
   & "C:\Program Files\mosquitto\mosquitto_pub.exe" -h 127.0.0.1 -t garden/node_garden/telemetry -f gateway\tb-gateway\samples\node_garden_telemetry.json
   ```
4. On CoreIOT, `garden-node` appears under the gateway (Devices list) with the 7 telemetry keys in **Latest telemetry**.

Evidence to save in `docs/evidence/`: `S1_gateway-connected-log_<yyyymmdd>.png` (steps 1–2) and `S1_garden-node-telemetry_<yyyymmdd>.png` (step 4).

## Notes

- Keep this virtual environment separate from `gateway\.venv`: the package installs a `paho` module that clashes with `paho-mqtt`.
- At runtime the gateway writes `config/backup/` (contains the access token), `config/connected_devices.json`, `config/statistics.json` and `logs/*` – all ignored by git.
- `mqtt.json` keeps a fixed `id`, otherwise the gateway rewrites the file on every start.
- A sub-device connects with its first message and is disconnected after 120 s without data.
- RPC params must be JSON booleans: `{"method": "setPump", "params": true}` publishes `true` to `cmnd/garden_relay/POWER1`.
