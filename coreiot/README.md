# coreiot – configuration exported from the CoreIOT platform

Technology elements: T11, T12, T13, T14, T15 · Report sections: 2.3.5, 3.4, 3.6

## Subfolders

| Folder | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| `dashboards/` | Dashboard exports | `<name>_<yyyymmdd>.json` | T11 | `garden_20261209.json` (12 widgets) |
| `rule_chains/` | Rule chain exports | `<name>_<yyyymmdd>.json` | T12, T13 | `garden_20261209.json` |
| `device_profiles/` | Device profile exports | `<name>_<yyyymmdd>.json` | T11 | `garden-node_20261209.json`, `garden-relay_20261209.json` |
| `ota/` | OTA notes (no binaries) | firmware title, versions, upload steps, logs | T14 | ota/README.md |

## Devices

The team shares one CoreIOT account at [app.coreiot.io](https://app.coreiot.io).

| Device | Type | Created by |
|---|---|---|
| `garden-gateway` | gateway (**Is gateway** ticked) | by hand |
| `node-hub` | direct device, own token (OTA) | by hand |
| `garden-node`, `garden-relay`, `garden-ai` | sub-devices of `garden-gateway` | the gateway, on first message |

Data keys and RPC methods: [docs/protocol.md](../docs/protocol.md) sections 1 and 6.

## Set up and run

1. Devices → add `garden-gateway` with **Is gateway**, and `node-hub`; copy each access token into the matching config file (never into git).
2. Rule chains → import `rule_chains/garden_<date>.json` (newest date) and save it.
3. Device profiles → import `garden-node` and `garden-relay`; open `garden-node` and check that its default rule chain is **Garden** (re-select it if the import left it empty).
4. Start the local gateway; check that the sub-devices `garden-node`, `garden-relay` and `garden-ai` appear and become active. Set their device profiles to `garden-node` / `garden-relay` if they were created with `default`.
5. Relations → on `garden-node` add a relation **Waters** from `garden-node` to `garden-relay` (the rule chain sends the pump RPC along it).
6. Server attributes of `garden-node` (Attributes → Server attributes → +):

   | Key | Type | Value | Used by |
   |---|---|---|---|
   | `moisture_threshold` | double | `35` | T12: water when soil moisture is below this (%) |
   | `watering_cooldown_s` | integer | `300` | T12: minimum time between two waterings |
   | `alert_threshold` | double | `25` | T13: alert when soil moisture falls below this (%) |
   | `discord_webhook_url` | string | webhook URL of the Discord channel (Channel settings → Integrations → Webhooks → Copy Webhook URL) | T13 |
   | `inactivityTimeout` | long | `150000` | device state: inactive 150 s after the last message (also on `garden-relay`) |

   The rule chain writes `last_watering_ts` and `alert_low` itself.
7. Dashboards → import `dashboards/garden_<date>.json`. The aliases select devices by name, so no ID needs editing.

## Must know

- Exports never contain tokens. The Discord webhook URL contains a secret token, so it lives in a server attribute of `garden-node`; the REST API node uses `${ss_discord_webhook_url}` as its URL, so the rule chain export stays clean. Check with `grep -rE "discord(app)?\.com/api/webhooks/[0-9]+" coreiot/` before committing.
- T11: the pump switch widget sends RPC `setPump` (`true`/`false`) and reads the state back from the `pump` telemetry. If `garden-relay` is inactive the gateway is not subscribed and the switch shows "Request timeout".
- T12: the "Need watering?" script compares `soil_moisture` with `moisture_threshold` and the time since `last_watering_ts` with `watering_cooldown_s`; the pump RPC goes to `garden-relay` through the **Waters** relation. Tasmota `PulseTime1` switches the pump off after 15 s.
- T13: an alert is sent only when the state changes (`alert_low` false → true, and true → false for "back to normal"), so a dry plant does not flood the chat.
- Device state: CoreIOT marks a device inactive after `inactivityTimeout` (default 600 s); the local gateway disconnects a silent sub-device after 120 s (`checkDeviceInactivity`). Retained MQTT messages reconnect devices whenever the gateway restarts its connector.
- T14: keep two firmware versions and the serial logs of the update as evidence.
- T15: evidence = sub-devices list, gateway activity, remote configuration of the gateway.
- Export file names: `<name>_<yyyymmdd>.json`.
