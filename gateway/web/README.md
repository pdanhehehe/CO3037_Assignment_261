# Local web UI (T10)

The Flask app subscribes only to the local Mosquitto broker. Its readings and
pump control therefore remain available over the LAN when the router's Internet
uplink is disconnected.

## Install and run

From the repository root, create the shared gateway environment and install:

```bash
python -m venv gateway/.venv
# Windows: gateway\.venv\Scripts\activate
# Linux/macOS: source gateway/.venv/bin/activate
pip install -r gateway/web/requirements.txt
copy gateway\.env.example gateway\.env
python gateway/web/app.py
```

Set `MQTT_HOST` in `gateway/.env` to the local broker address. Browse to
`http://<gateway-PC-IP>:5000` from a device on the same LAN. The page refreshes
every three seconds.

## API

| Method | Path | Purpose |
|---|---|---|
| `GET` | `/` | Local monitoring page |
| `GET` | `/api/state` | Latest telemetry and receive time, pump, node_hub/relay availability, AI event, and broker connection state |
| `POST` | `/api/pump` | Accepts `{"state":"ON"}` or `{"state":"OFF"}` and publishes to `cmnd/garden_relay/POWER1` |

Invalid pump states return HTTP 400. When the broker is disconnected, pump
commands return HTTP 503 instead of being queued for a later connection.

## Hardware demonstration

Start Mosquitto and the relay board, run the app, and publish telemetry to
`garden/node_garden/telemetry`. Verify that readings and retained status topics
appear on the page. Press both pump buttons and confirm the matching ON/OFF
command on the local broker. Disconnect the router's Internet uplink while
keeping Wi-Fi and the LAN broker active, then repeat the read and control steps.
Save the page screenshot and offline-control video in `docs/evidence/` after
performing that hardware demonstration.
