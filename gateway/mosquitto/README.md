# gateway/mosquitto – local MQTT broker

Role: the broker every local device talks to – node_hub, the relay board, ThingsBoard IoT Gateway and the Python services (T08). Topics: [docs/protocol.md](../../docs/protocol.md) section 4.

## Setup

1. Install Eclipse Mosquitto 2.x for Windows (64-bit) from [mosquitto.org](https://mosquitto.org/download/).
2. The installer adds a Windows service bound to localhost only. In PowerShell **as Administrator**:
   ```powershell
   Stop-Service mosquitto; Set-Service mosquitto -StartupType Manual
   ```
   Check: `Get-Service mosquitto` shows `Stopped`, start type `Manual`.
3. Allow `mosquitto.exe` through the Windows firewall on **private** networks (Windows asks on the first run).

## Run

From the repository root:

```powershell
& "C:\Program Files\mosquitto\mosquitto.exe" -c gateway\mosquitto\mosquitto.conf -v
```

## Test

In a second terminal:

```powershell
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -t "#" -v
& "C:\Program Files\mosquitto\mosquitto_pub.exe" -h 127.0.0.1 -t test/hello -m ok
```

The subscriber prints `test/hello ok`. From another device on the LAN, use the PC IP instead of `127.0.0.1`.

## Notes

- Anonymous access is for development only; `mosquitto.conf` explains how to enable a password file (`passwd`, ignored by git).
- Retained messages are kept in memory only (`persistence false`): after a broker restart they are lost until the devices reconnect and publish again (LWT/availability at once, relay state on its next change or `tele` period).
