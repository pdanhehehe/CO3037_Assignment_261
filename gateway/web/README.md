# Local monitoring and control UI (T10)

This Flask service subscribes to the telemetry and relay topics defined in `docs/protocol.md`, presents current readings, and publishes `ON` or `OFF` to `cmnd/garden_relay/POWER1`.

## Install and run

From the repository root in PowerShell:

```powershell
py -m venv gateway\.venv
gateway\.venv\Scripts\pip.exe install -r gateway\web\requirements.txt
gateway\.venv\Scripts\python.exe gateway\web\app.py
```

Open `http://localhost:5000`. To use it from another device on the same trusted LAN, open `http://<gateway-pc-ip>:5000` and allow Python through the Windows firewall on the Private profile.

The service uses the Mosquitto broker at `127.0.0.1:1883` by default. Configure another broker with environment variables before starting:

```powershell
$env:MQTT_HOST = "192.168.1.10"
$env:MQTT_PORT = "1883"
$env:MQTT_USERNAME = ""
$env:MQTT_PASSWORD = ""
$env:WEB_HOST = "0.0.0.0"
$env:WEB_PORT = "5000"
gateway\.venv\Scripts\python.exe gateway\web\app.py
```

The JSON API is `GET /api/status` and `POST /api/pump` with `{"state":"ON"}` or `{"state":"OFF"}`. The UI reports the relay's actual state from `stat/garden_relay/POWER1` or `tele/garden_relay/STATE`, rather than treating a published command as confirmation.

Run behind a trusted local network. The development service has no user login or TLS; do not expose it directly to the public Internet.
