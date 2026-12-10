# gateway – software running on the gateway PC

Technology elements: T08, T09, T10, T15, N01 · Report sections: 2.3.3, 3.4, 3.5, 3.7

## Subfolders

| Folder | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| `mosquitto/` | Local MQTT broker configuration | `mosquitto.conf` (listener 1883 on all interfaces, anonymous during development) | T08 | done |
| `tb-gateway/` | ThingsBoard IoT Gateway 3.8.6 configuration | `config/tb_gateway.example.json`, `config/mqtt.json`, `config/logs.json`, `logs/.gitkeep`, `samples/` | T08, T15 | done (verified with the simulator) |
| `ai/` | Event detection service | `anomaly_service.py`, `requirements.txt` | T09 | implemented; verified with the simulator |
| `web/` | Local monitoring and control UI (Flask) | `app.py`, `requirements.txt` | T10 | implemented; verified with the simulator |
| `assistant/` | LLM assistant with function calling | `assistant.py`, `requirements.txt` | N01 | implemented; not run yet (needs an LLM key) |

File in this folder: `.env.example` – broker address, web port, log level and LLM settings for `ai`, `web` and `assistant`; copy it to `.env`.

Topics and data keys come from [docs/protocol.md](../docs/protocol.md).

## Set up and run

Two separate virtual environments:

```powershell
# ThingsBoard IoT Gateway – own environment
py -m venv gateway\tb-gateway\.venv
gateway\tb-gateway\.venv\Scripts\pip.exe install thingsboard-gateway==3.8.6

# ai, web, assistant – shared environment
py -m venv gateway\.venv
gateway\.venv\Scripts\pip.exe install -r gateway\web\requirements.txt -r gateway\ai\requirements.txt -r gateway\assistant\requirements.txt
```

Start order, each in its own terminal:

```powershell
& "C:\Program Files\mosquitto\mosquitto.exe" -c gateway\mosquitto\mosquitto.conf -v
cd gateway\tb-gateway; .\.venv\Scripts\Activate.ps1; $env:TB_GW_CONFIG_DIR = "config"; thingsboard-gateway
gateway\.venv\Scripts\python.exe gateway\web\app.py
```

## Must know

- Keep the two environments apart: `thingsboard-gateway` installs a module named `paho` that clashes with `paho-mqtt` used by the other services.
- Start the gateway inside `gateway\tb-gateway` with `TB_GW_CONFIG_DIR=config`; the `logs/` folder must exist.
- At runtime the gateway writes `config/backup/` (contains the **access token**), `connected_devices.json` and `statistics.json` – all ignored by git.
- The Mosquitto installer adds a Windows service on port 1883 (localhost only): stop it and set it to Manual before using our config.
- Allow Mosquitto and Python through the Windows firewall on private networks; give the PC a fixed IP on the 2.4 GHz WPA2-Personal Wi-Fi.
- RPC method filters are regex searches – anchor them (`^setPump$`); RPC params must be JSON booleans.
- Anonymous MQTT is for development only; a broker password file (`mosquitto/passwd`) is never committed.
