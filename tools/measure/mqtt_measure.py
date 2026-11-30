"""Capture raw telemetry timing, ESP-NOW sequence gaps, and pump response time."""

import argparse
import csv
import json
import statistics
import threading
import time
from datetime import datetime, timezone
from pathlib import Path

import paho.mqtt.client as mqtt

RESULTS = Path(__file__).resolve().parent / "results"
TELEMETRY_TOPIC = "garden/node_garden/telemetry"
PUMP_STATE_TOPIC = "stat/garden_relay/POWER1"
PUMP_COMMAND_TOPIC = "cmnd/garden_relay/POWER1"


def utc_now():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds")


def output_path(name):
    RESULTS.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    return Path(name) if name else RESULTS / f"{stamp}.csv"


def save_csv(path, rows, columns):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8-sig") as stream:
        writer = csv.DictWriter(stream, fieldnames=columns, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


def summarize(values, unit):
    if not values:
        print("No successful samples to summarize.")
        return
    print(f"samples={len(values)} mean={statistics.fmean(values):.2f}{unit} "
          f"min={min(values):.2f}{unit} max={max(values):.2f}{unit}")


class LocalBrokerCapture:
    def __init__(self, host, port, username, password, topic, on_payload):
        self.topic = topic
        self.on_payload = on_payload
        self.connected = threading.Event()
        self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2,
                                  client_id=f"measure-{int(time.time())}")
        if username:
            self.client.username_pw_set(username, password)
        self.client.on_connect = self._on_connect
        self.client.on_disconnect = self._on_disconnect
        self.client.on_message = self._on_message
        self.host = host
        self.port = port

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            return
        self.connected.set()
        if self.topic:
            client.subscribe(self.topic, qos=1)

    def _on_disconnect(self, client, userdata, disconnect_flags, reason_code, properties):
        self.connected.clear()

    def _on_message(self, client, userdata, message):
        self.on_payload(message.topic, message.payload.decode("utf-8", errors="replace").strip(),
                        time.time_ns() // 1_000_000)

    def start(self, timeout=12):
        self.client.connect(self.host, self.port, keepalive=30)
        self.client.loop_start()
        if not self.connected.wait(timeout):
            self.client.loop_stop()
            raise RuntimeError(f"could not connect to local broker {self.host}:{self.port}")

    def close(self):
        if self.client.is_connected():
            self.client.disconnect()
        self.client.loop_stop()


def add_common_arguments(parser):
    parser.add_argument("--host", default="localhost", help="local Mosquitto host")
    parser.add_argument("--port", type=int, default=1883)
    parser.add_argument("--username", default="")
    parser.add_argument("--password", default="")
    parser.add_argument("--output", help="CSV path; defaults to tools/measure/results/<timestamp>.csv")
    parser.add_argument("--distance-m", default="", help="device-to-hub distance during measurement")
    parser.add_argument("--wifi-condition", default="", help="router/channel or other Wi-Fi conditions")
    parser.add_argument("--device-count", default="", help="number of active Wi-Fi/IoT devices")
    parser.add_argument("--notes", default="", help="additional measurement conditions")


def metadata(args):
    return {
        "condition_distance_m": args.distance_m,
        "condition_wifi": args.wifi_condition,
        "condition_device_count": args.device_count,
        "condition_notes": args.notes,
    }


def run_telemetry(args, measure):
    rows = []
    complete = threading.Event()
    previous_seq = None
    cumulative_lost = 0

    def on_payload(topic, payload, received_ms):
        nonlocal previous_seq, cumulative_lost
        try:
            item = json.loads(payload)
            if not isinstance(item, dict) or not isinstance(item.get("seq"), int):
                return
        except json.JSONDecodeError:
            return

        seq = item["seq"] & 0xFFFF
        delta = None
        lost = 0
        if previous_seq is not None:
            delta = (seq - previous_seq) & 0xFFFF
            if 1 < delta < 0x8000:
                lost = delta - 1
                cumulative_lost += lost
            if delta == 0 or delta >= 0x8000:
                # Duplicate or stale sequence: record it, but keep the newest baseline.
                pass
            else:
                previous_seq = seq
        else:
            previous_seq = seq

        device_ts = item.get("ts")
        latency_ms = received_ms - int(device_ts) if isinstance(device_ts, (int, float)) else ""
        row = {
            "measurement": measure,
            "observed_at_utc": utc_now(),
            "topic": topic,
            "seq": seq,
            "seq_delta": "" if delta is None else delta,
            "lost_before": lost,
            "cumulative_lost": cumulative_lost,
            "device_ts_ms": "" if device_ts is None else int(device_ts),
            "local_mqtt_received_at_ms": received_ms,
            "local_mqtt_latency_ms": latency_ms,
            "soil_moisture": item.get("soil_moisture", ""),
            "soil_raw": item.get("soil_raw", ""),
            "air_temperature": item.get("air_temperature", ""),
            "air_humidity": item.get("air_humidity", ""),
            "ble_seq": item.get("ble_seq", ""),
            "ble_connected": item.get("ble_connected", ""),
            **metadata(args),
        }
        rows.append(row)
        latency_text = f" latency={latency_ms}ms" if latency_ms != "" else " ts=missing"
        print(f"sample={len(rows)} seq={seq} lost={cumulative_lost}{latency_text}")
        if len(rows) >= args.count:
            complete.set()

    capture = LocalBrokerCapture(args.host, args.port, args.username, args.password,
                                 TELEMETRY_TOPIC, on_payload)
    capture.start()
    try:
        if not complete.wait(args.timeout):
            print(f"Stopped after {len(rows)} of {args.count} requested samples.")
    finally:
        capture.close()

    path = output_path(args.output or str(RESULTS / f"{measure}_{datetime.now().strftime('%Y%m%d_%H%M%S')}.csv"))
    columns = ["measurement", "observed_at_utc", "topic", "seq", "seq_delta", "lost_before",
               "cumulative_lost", "device_ts_ms", "local_mqtt_received_at_ms", "local_mqtt_latency_ms",
               "soil_moisture", "soil_raw", "air_temperature", "air_humidity", "ble_seq", "ble_connected",
               "condition_distance_m", "condition_wifi", "condition_device_count", "condition_notes"]
    save_csv(path, rows, columns)
    print(f"Saved {len(rows)} raw samples to {path}")
    if measure == "local-mqtt-latency":
        summarize([float(row["local_mqtt_latency_ms"]) for row in rows if row["local_mqtt_latency_ms"] != ""], " ms")
    if measure == "soil-stability":
        soil_values = [float(row["soil_raw"]) for row in rows if row["soil_raw"] != ""]
        summarize(soil_values, " ADC")
        if soil_values:
            print(f"soil_raw range={max(soil_values) - min(soil_values):.2f} ADC "
                  f"population_stddev={statistics.pstdev(soil_values):.2f} ADC")
    if rows:
        print(f"ESP-NOW sequence gaps observed={rows[-1]['cumulative_lost']}")


def run_control_latency(args):
    lock = threading.Lock()
    current_state = {"value": None}
    expected_state = {"value": None}
    ack_time = {"value": None}
    ack_event = threading.Event()
    initial_state_event = threading.Event()

    def on_payload(topic, payload, received_ms):
        value = payload.upper()
        if value not in ("ON", "OFF"):
            return
        with lock:
            previous = current_state["value"]
            current_state["value"] = value
            initial_state_event.set()
            if expected_state["value"] == value and previous != value:
                ack_time["value"] = received_ms
                ack_event.set()

    capture = LocalBrokerCapture(args.host, args.port, args.username, args.password,
                                 PUMP_STATE_TOPIC, on_payload)
    capture.start()
    rows = []
    successful_ms = []
    try:
        if not initial_state_event.wait(args.timeout):
            raise RuntimeError("No retained POWER1 status received; publish/restore relay state before measuring.")

        for sample in range(1, args.trials + 1):
            with lock:
                current = current_state["value"]
                requested = "OFF" if current == "ON" else "ON"
                expected_state["value"] = requested
                ack_time["value"] = None
                ack_event.clear()
            sent_ms = time.time_ns() // 1_000_000
            publish = capture.client.publish(PUMP_COMMAND_TOPIC, requested, qos=1, retain=False)
            if publish.rc != mqtt.MQTT_ERR_SUCCESS:
                raise RuntimeError("local broker rejected a pump command")
            acknowledged = ack_event.wait(args.timeout)
            with lock:
                received_ms = ack_time["value"]
                reported_state = current_state["value"]
                expected_state["value"] = None
            latency = received_ms - sent_ms if acknowledged and received_ms is not None else ""
            if latency != "":
                successful_ms.append(latency)
            rows.append({
                "measurement": "pump-command-response",
                "sample": sample,
                "requested_state": requested,
                "command_topic": PUMP_COMMAND_TOPIC,
                "state_topic": PUMP_STATE_TOPIC,
                "sent_at_utc": datetime.fromtimestamp(sent_ms / 1000, timezone.utc).isoformat(timespec="milliseconds"),
                "sent_at_ms": sent_ms,
                "reported_at_ms": "" if received_ms is None else received_ms,
                "response_latency_ms": latency,
                "result": "ok" if acknowledged else "timeout",
                "reported_state": reported_state,
                **metadata(args),
            })
            print(f"sample={sample} command={requested} result={rows[-1]['result']} "
                  f"latency={latency if latency != '' else 'timeout'}")
            time.sleep(args.pause)
    finally:
        capture.close()

    path = output_path(args.output or str(RESULTS / f"control_{datetime.now().strftime('%Y%m%d_%H%M%S')}.csv"))
    columns = ["measurement", "sample", "requested_state", "command_topic", "state_topic", "sent_at_utc",
               "sent_at_ms", "reported_at_ms", "response_latency_ms", "result", "reported_state",
               "condition_distance_m", "condition_wifi", "condition_device_count", "condition_notes"]
    save_csv(path, rows, columns)
    print(f"Saved {len(rows)} raw samples to {path}")
    summarize(successful_ms, " ms")


def build_parser():
    parser = argparse.ArgumentParser(description="Record raw local MQTT measurements for the garden project.")
    sub = parser.add_subparsers(dest="command", required=True)

    loss = sub.add_parser("espnow-loss", help="count ESP-NOW sequence gaps carried by telemetry")
    add_common_arguments(loss)
    loss.add_argument("--count", type=int, default=100, help="number of telemetry packets to capture")
    loss.add_argument("--timeout", type=float, default=1800, help="maximum capture duration in seconds")

    latency = sub.add_parser("local-mqtt-latency", help="compare node ts with local MQTT receive time")
    add_common_arguments(latency)
    latency.add_argument("--count", type=int, default=30)
    latency.add_argument("--timeout", type=float, default=600)

    soil = sub.add_parser("soil-stability", help="capture soil_raw samples under fixed soil conditions")
    add_common_arguments(soil)
    soil.add_argument("--count", type=int, default=180, help="180 samples at 10 s intervals is about 30 minutes")
    soil.add_argument("--timeout", type=float, default=3600)

    control = sub.add_parser("pump-latency", help="measure command-to-reported-state response on local MQTT")
    add_common_arguments(control)
    control.add_argument("--trials", type=int, default=20)
    control.add_argument("--timeout", type=float, default=5)
    control.add_argument("--pause", type=float, default=1)
    return parser


def main():
    parser = build_parser()
    args = parser.parse_args()
    if args.command == "espnow-loss":
        run_telemetry(args, "espnow-loss")
    elif args.command == "local-mqtt-latency":
        run_telemetry(args, "local-mqtt-latency")
    elif args.command == "soil-stability":
        run_telemetry(args, "soil-stability")
    elif args.command == "pump-latency":
        run_control_latency(args)


if __name__ == "__main__":
    main()
