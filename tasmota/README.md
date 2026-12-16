# tasmota – relay board YD-ESP32-C3-4IN4OUT running Tasmota

Technology elements: T08 (actuator on the local network), T11, T12 (pump control) · Report sections: 3.1, 3.2

## Files

This folder has no subfolders.

| File | What it is | What it must contain | Elements | Status |
|---|---|---|---|---|
| [yd-esp32-c3-4in4out.template.json](yd-esp32-c3-4in4out.template.json) | Tasmota template of the board | GPIO map: relays on GPIO4–7, buttons on GPIO0, 1, 8, 9 | T08 | created |
| [relay-board-setup.example.txt](relay-board-setup.example.txt) | Setup commands as `Backlog` lines | Template, relay names, safety options, MQTT settings, verification checks; `<PC IP>` placeholder | T08 | created |

Relays: `POWER1` = pump · `POWER2–4` = spare (nothing connected). Topics and RPC mapping are defined in [docs/protocol.md](../docs/protocol.md).

## Safety Rules (Read Before Touching the Board)

- **Never use `J1`** (the yellow 2-pin terminal): it is the **220 V AC** input. Use low-voltage DC only, and do **not** solder on this board.
- **Keep the submersible pump under water** whenever it runs to avoid dry-run damage.
- **Keep `PulseTime1 115` enabled:** it enforces a 15-second hardware failsafe shutoff on `POWER1` regardless of who sent `ON` (CoreIOT RPC, local web UI, LLM assistant, or physical button).
- **Never commit configuration backups (`*.dmp`):** they contain your Wi-Fi password and are ignored by git.

## Power and Pump Wiring

The board comes in a closed case: every connection below is on the case edge. Do not open the case or wire anything inside it.

- **Ports on the case edge:**
  - **`USB-C`**: CH340 USB-to-serial port – flashes Tasmota and powers the logic.
  - **`USB-A`** (green, printed `USB2`): native USB of the ESP32-C3 (`D+`/`D−` = `GPIO18`/`GPIO19`); not used (powering the pump from it resets the board, see below).
  - **DC jack** (printed `DC 7~45V`): main supply for the relays.
  - **Antenna** (ESP32-C3-WROOM-02U module): screw it on before powering the board.
- **Board power:** `USB-C` alone powers only the logic; the relays need an adapter of **7–45 V DC** (at least 1 A) in the DC jack. Tested on 16/12/2026: with only `USB-C`, `POWER1 ON` was reported but relay 1 did not switch; with an 8.4 V adapter in the DC jack the relay switched and the pump ran.
- **Pump supply:** use a **separate 5 V USB charger** for the pump. When the pump drew from the board's own `USB-A` port, its start-up current reset the board each time relay 1 closed (`LWT Offline`, uptime back to a few seconds).
- **Pump wiring** – the relay contacts only switch; the pump needs a 5 V source in series (an old USB-A cable plugged into a USB charger):
  1. Red wire (`+5 V`) → **`COM`** of relay 1 (terminal `P1`: pin 1 `NO`, pin 2 `COM`, pin 3 `NC`).
  2. **`P1` pin 1 (`NO`)** → Pump (`+`).
  3. Black wire (`GND`) → Pump (`−`).
  4. **Cut and insulate the white and green data wires separately** (they connect directly to `GPIO18` / `GPIO19`).

## Flashing Tasmota

1. Install the **CH340** USB-to-serial driver on Windows if no COM port appears (Device Manager shows `USB-SERIAL CH340 (COMx)`).
2. Screw on the antenna, then connect the board via **`USB-C`**.
3. Open Chrome or Edge and go to [tasmota.github.io/install](https://tasmota.github.io/install/).
4. Select **Tasmota (ESP32-C3)** → Connect COM port → tick **Erase device** → Install.
5. After reboot, connect a phone/laptop to the open `tasmota_XXXX` Wi-Fi AP, open `http://192.168.4.1`, and enter the team's **2.4 GHz** Wi-Fi SSID and password.
6. Note the board's new IP address. Tested version: **Tasmota 16.0.0** (`tasmota32c3`), recorded in the root [README.md](../README.md).

## Console Setup

1. Ensure Mosquitto is running on the gateway PC ([gateway/mosquitto/README.md](../gateway/mosquitto/README.md)).
2. Open `http://<relay_board_ip>` → **Tools → Console**.
3. Paste each line below **one at a time** (also stored in [relay-board-setup.example.txt](relay-board-setup.example.txt); replace `<PC IP>` with the gateway PC's fixed LAN IP in step 4):

```text
Backlog Template {"NAME":"YD-ESP32-C3-4IN4OUT","GPIO":[32,33,0,0,224,225,226,227,34,35,0,0,0,0,0,0,0,0,0,0,0,0],"FLAG":0,"BASE":1}; Module 0
Backlog FriendlyName1 Pump; FriendlyName2 Spare2; FriendlyName3 Spare3; FriendlyName4 Spare4
Backlog PowerOnState 0; PulseTime1 115; SetOption1 1; PowerRetain 1
Backlog MqttHost <PC IP>; MqttPort 1883; Topic garden_relay; TelePeriod 60
```

- `PowerOnState 0`: keeps relays OFF at boot.
- `PulseTime1 115`: sets 15 s auto-OFF (`>= 112` means `value − 100` seconds).
- `SetOption1 1`: restricts buttons to single-press only.
- `PowerRetain 1`: retains `stat/garden_relay/POWER1`.
- `Topic garden_relay`, `TelePeriod 60`: sets MQTT topic prefix and 60 s state telemetry (board reboots after this line).

4. After reboot, verify each saved setting by running the command names without arguments:

```text
Template
Module
FriendlyName
PowerOnState
PulseTime1
SetOption1
PowerRetain
MqttHost
MqttPort
Topic
TelePeriod
```

## Smoke Test S2 & Evidence

With Mosquitto running on the gateway PC, verify all 3 checks:

- [ ] Publish `ON` (retain **unchecked**) to `cmnd/garden_relay/POWER1` → relay 1 clicks, `stat/garden_relay/POWER1` reports `ON`, and automatically returns to `OFF` after 15 s.
- [ ] Switch the pump ON/OFF **20–30 times consecutively** → board does **not** brownout/reset (if it resets, power the pump from a separate 5 V USB supply).
- [ ] `tele/garden_relay/LWT` reports `Online` (retained).

Save evidence in [docs/evidence/](../docs/evidence/):
- `S2_relay-30-switches_<yyyymmdd>.mp4`
- `S2_mqtt-stat-power1_<yyyymmdd>.png`

## Must Know

- Tasmota accepts `ON` / `OFF` / `TOGGLE` and `true` / `false` — **not** quoted strings like `"true"`.
- Commands sent from CoreIOT (`setPump` RPC), the local gateway web UI, or the LLM assistant all publish to `cmnd/garden_relay/POWER1`.
