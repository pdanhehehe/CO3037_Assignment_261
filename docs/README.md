# docs – protocol, evidence and diagrams

Technology elements: all (evidence) · Report sections: 2.1, 2.2, 2.3.2, 3.1, self-assessment table

## Contents

| Item | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| [protocol.md](protocol.md) | Single source of truth for names, UUIDs, packets, topics, RPC | devices, BLE link, ESP-NOW packet, MQTT topics, control ownership, RPC, open decisions | all | draft |
| [initial-issues.md](initial-issues.md) | Task list in batches to create the GitHub issues | setup and purchases, protocol agreement, S1–S5, Core, Backup/Extra, measurements, video and report | all | 24 tasks in 5 batches |
| `evidence/` | Proof that each claimed element works | screenshots, logs, short videos, named as below | all | S1, T08, T09, T11, T12, T13, T15 so far |
| `diagrams/` | Figures for the report, with their editable source | Figure 2.1 architecture, Figure 2.2 functional decomposition, Figure 3.1 wiring | – | `.drawio` + `.png` for all three |

## Evidence naming

`<ID>_<short-description>_<yyyymmdd>.<ext>`, e.g. `T06_espnow-rx-log_20261115.png`, `S2_relay-30-switches_20261108.mp4`.

| Prefix | Meaning |
|---|---|
| `T01`–`T15` | technology elements |
| `N01`–`N07` | advanced features |
| `S1`–`S5` | smoke tests |
| `M` | measurements (raw data stays in `tools/measure/results/`) |

## Set up and run

- Save evidence as soon as something works – an element without evidence earns no points.
- Diagrams: keep the editable source (e.g. `.drawio`) next to the exported `.png` with the same base name.

## Must know

- Change `protocol.md` before the code, and only with the agreement of the whole team.
- Evidence must not show tokens, passwords or the Discord webhook URL – crop or blur them.
- Keep videos short (under ~50 MB each); put longer recordings in the demo video instead.
