# tasmota – relay board YD-ESP32-C3-4IN4OUT running Tasmota

Technology elements: T08 (actuator on the local network), T11, T12 (pump control) · Report sections: 3.1, 3.2

## Files

This folder has no subfolders.

| File | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| `yd-esp32-c3-4in4out.template.json` | Tasmota template of the board | GPIO map: relays on GPIO4–7, buttons on GPIO0, 1, 8, 9 | T08 | to create |
| `relay-board-setup.example.txt` | Setup commands as Backlog lines | template, relay names, safety options, MQTT settings, final check; `<PC IP>` placeholder | T08 | to create |

Relays: POWER1 pump · POWER2–4 spare (nothing connected). Topics in [docs/protocol.md](../docs/protocol.md).

## Set up and run

1. Flash Tasmota (ESP32-C3 build) over the **USB-B** port (CH340 – install its driver) with the Tasmota web installer.
2. Join the board to the 2.4 GHz Wi-Fi from its access point page.
3. Paste the lines of `relay-board-setup.example.txt` into the Tasmota console, one at a time, with your PC IP.
4. Smoke test S2: publish `ON` to `cmnd/garden_relay/POWER1` (retain unchecked) → relay 1 clicks, `stat/garden_relay/POWER1` = `ON`, and it returns to `OFF` after 15 s.

## Must know

- **Never use J1** (yellow 2-pin socket): it is the **220 V AC** input. Low-voltage DC only, no soldering on this board.
- Power: 9–12 V adapter into the DC jack P7 (preferred), or a 5 V USB charger into USB-B **plus jumper P6** (USB-B alone powers the logic only).
- The schematic names the two USB ports opposite to the vendor readme – always say "USB-A" (native USB of the C3, its VCC feeds the pump) and "USB-B" (CH340, flashing).
- Pump wiring through an old USB-A cable: red (+5 V) → P1 pin 2 (COM), P1 pin 1 (NO) → pump (+), black → pump (−); **cut and insulate the white and green data wires separately**.
- The pump must be under water whenever it runs.
- `PulseTime1 115` switches the pump off after 15 s – the hardware failsafe, keep it.
- Commands accept `ON` / `OFF` / `TOGGLE` and `true` / `false`, not the string `"true"` with quotes.
- Configuration backups (`*.dmp`) contain the Wi-Fi password and are ignored by git.
