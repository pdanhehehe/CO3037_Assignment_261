# coreiot – configuration exported from the CoreIOT platform

Technology elements: T11, T12, T13, T14, T15 · Report sections: 2.3.5, 3.4, 3.6

## Subfolders

Created when the first export exists.

| Folder | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| `dashboards/` | Dashboard exports | `<name>_<yyyymmdd>.json` | T11 | to create |
| `rule_chains/` | Rule chain exports | `<name>_<yyyymmdd>.json` | T12, T13 | to create |
| `device_profiles/` | Device profile exports | `<name>_<yyyymmdd>.json` | T11 | to create |
| `ota/` | OTA notes (no binaries) | firmware title, versions, upload steps, logs | T14 | to create |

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
2. Import the device profiles, then the rule chains, then the dashboards from this folder (newest date first).
3. Start the local gateway; check that the sub-devices appear and become active.

## Must know

- Exports never contain tokens. The Telegram Bot API puts the bot token in the URL: replace it with `TELEGRAM_BOT_TOKEN` before committing.
- T11: the pump switch widget sends one-way RPC `setPump` and reads the state back from the `pump` telemetry.
- T12: the rule needs a relation `garden-node` → `garden-relay` (or a change-originator node) to send the RPC, and a wait time between two waterings.
- T14: keep two firmware versions and the serial logs of the update as evidence.
- T15: evidence = sub-devices list, gateway activity, remote configuration of the gateway.
- Export file names: `<name>_<yyyymmdd>.json`.
