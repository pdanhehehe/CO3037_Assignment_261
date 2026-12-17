"""Gateway AI event detection service for Smart Mini Garden (Element T09).

Subscribes to local Mosquitto topics:
  - garden/node_garden/telemetry
  - stat/garden_relay/POWER1

Publishes detected events to:
  - garden/ai/events
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import pickle
import signal
import sys
import threading
import time
from collections import deque
from dataclasses import dataclass
from pathlib import Path
from typing import Any

import numpy as np
import paho.mqtt.client as mqtt
from dotenv import load_dotenv
from sklearn.ensemble import IsolationForest
from sklearn.pipeline import Pipeline
from sklearn.preprocessing import StandardScaler

TELEMETRY_TOPIC = "garden/node_garden/telemetry"
PUMP_STATE_TOPIC = "stat/garden_relay/POWER1"
EVENTS_TOPIC = "garden/ai/events"
VERBOSE = os.getenv("AI_VERBOSE", "0").strip().lower() in ("1", "true", "yes")

DEFAULT_MODEL_PATH = Path(__file__).resolve().parent / "model.pkl"
DEFAULT_ENV_PATH = Path(__file__).resolve().parents[1] / ".env"


@dataclass(frozen=True)
class DetectorConfig:
    cooldown_s: float = 300.0
    pump_check_delay_s: float = 60.0
    pump_min_gain_pct: float = 3.0
    telemetry_timeout_s: float = 60.0
    stuck_window: int = 30
    soil_raw_min: int = 50
    soil_raw_max: int = 4050
    zscore_window: int = 30
    zscore_threshold: float = 3.0
    iforest_threshold: float = -0.05


def _env_float(name: str, default: float) -> float:
    raw = os.getenv(name)
    return float(raw) if raw not in (None, "") else default


def _env_int(name: str, default: int) -> int:
    raw = os.getenv(name)
    return int(raw) if raw not in (None, "") else default


def load_config_from_env() -> DetectorConfig:
    return DetectorConfig(
        cooldown_s=_env_float("AI_COOLDOWN_S", 300.0),
        pump_check_delay_s=_env_float("AI_PUMP_CHECK_DELAY_S", 60.0),
        pump_min_gain_pct=_env_float("AI_PUMP_MIN_GAIN_PCT", 3.0),
        telemetry_timeout_s=_env_float("AI_TELEMETRY_TIMEOUT_S", 60.0),
        stuck_window=_env_int("AI_STUCK_WINDOW", 30),
        zscore_threshold=_env_float("AI_ZSCORE_THRESHOLD", 3.0),
        iforest_threshold=_env_float("AI_IFOREST_THRESHOLD", -0.05),
    )


def build_baseline_training_arrays(seed: int = 42) -> tuple[np.ndarray, np.ndarray]:
    """Generate baseline normal garden operating distributions for IsolationForest.

    Covers normal mini-garden ranges:
      - soil_moisture: 25% .. 80%
      - air_temperature: 20 C .. 36 C
      - air_humidity: 40 %RH .. 85 %RH
    """
    rng = np.random.default_rng(seed)
    n = 600
    soil = rng.uniform(25.0, 80.0, size=n)
    temp = rng.normal(28.5, 3.0, size=n).clip(19.0, 37.0)
    hum = (72.0 - 1.2 * (temp - 28.5) + rng.normal(0.0, 6.0, size=n)).clip(40.0, 90.0)
    x_full = np.column_stack([soil, temp, hum])
    x_soil = soil.reshape(-1, 1)
    return x_full, x_soil


def fit_models(x_full: np.ndarray, x_soil: np.ndarray) -> dict[str, Pipeline]:
    full_pipe = Pipeline(
        [
            ("scaler", StandardScaler()),
            ("iforest", IsolationForest(contamination=0.02, random_state=42)),
        ]
    )
    soil_pipe = Pipeline(
        [
            ("scaler", StandardScaler()),
            ("iforest", IsolationForest(contamination=0.02, random_state=42)),
        ]
    )
    full_pipe.fit(x_full)
    soil_pipe.fit(x_soil)
    return {"full": full_pipe, "soil": soil_pipe}


def train_from_csv(csv_path: Path, output_path: Path = DEFAULT_MODEL_PATH) -> None:
    """Train IsolationForest models from a CSV containing real normal telemetry."""
    full_rows: list[list[float]] = []
    soil_rows: list[list[float]] = []
    with csv_path.open("r", encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            if not row.get("soil_moisture"):
                continue
            soil = float(row["soil_moisture"])
            soil_rows.append([soil])
            if row.get("air_temperature") and row.get("air_humidity"):
                full_rows.append(
                    [soil, float(row["air_temperature"]), float(row["air_humidity"])]
                )

    if len(soil_rows) < 20:
        raise ValueError("Need at least 20 valid soil_moisture rows in training CSV.")

    x_soil = np.asarray(soil_rows, dtype=float)
    if len(full_rows) >= 20:
        x_full = np.asarray(full_rows, dtype=float)
    else:
        x_full, _ = build_baseline_training_arrays()

    models = fit_models(x_full, x_soil)
    with output_path.open("wb") as f:
        pickle.dump(models, f)
    print(
        f"[AI] Trained model saved to {output_path} "
        f"(full_rows={len(x_full)}, soil_rows={len(x_soil)})"
    )


def load_or_create_models(model_path: Path = DEFAULT_MODEL_PATH) -> dict[str, Pipeline]:
    if model_path.exists():
        with model_path.open("rb") as f:
            return pickle.load(f)
    x_full, x_soil = build_baseline_training_arrays()
    return fit_models(x_full, x_soil)


class GardenAnomalyMonitor:
    """Evaluates telemetry and relay states to emit deduplicated AI event dicts."""

    def __init__(
        self,
        config: DetectorConfig | None = None,
        models: dict[str, Pipeline] | None = None,
        start_monotonic: float | None = None,
    ) -> None:
        self.cfg = config or DetectorConfig()
        self.models = models or load_or_create_models()
        now = time.monotonic() if start_monotonic is None else start_monotonic

        self.last_telemetry_at: float = now
        self.last_soil_moisture: float | None = None
        self.raw_window: deque[int] = deque(maxlen=self.cfg.stuck_window)
        self.moisture_window: deque[float] = deque(maxlen=self.cfg.zscore_window)

        self.pump_is_on: bool = False
        self.moisture_at_pump_on: float | None = None
        self.pending_pump_check: tuple[float, float | None] | None = None

        self.last_sent_at: dict[str, float] = {}

    def _emit_if_allowed(
        self,
        event_type: str,
        severity: str,
        message: str,
        now_monotonic: float,
        now_epoch_ms: int | None = None,
    ) -> dict[str, Any] | None:
        prev = self.last_sent_at.get(event_type)
        if prev is not None and (now_monotonic - prev) < self.cfg.cooldown_s:
            return None

        self.last_sent_at[event_type] = now_monotonic
        ts_ms = int(time.time() * 1000) if now_epoch_ms is None else now_epoch_ms
        return {
            "ts": ts_ms,
            "type": event_type,
            "severity": severity,
            "message": message,
        }

    def handle_pump_state(
        self, payload: str, now_monotonic: float | None = None
    ) -> list[dict[str, Any]]:
        now = time.monotonic() if now_monotonic is None else now_monotonic
        state = payload.strip().upper()
        if state == "ON":
            if not self.pump_is_on:
                self.pump_is_on = True
                self.moisture_at_pump_on = self.last_soil_moisture
                self.pending_pump_check = None
        elif state == "OFF":
            if self.pump_is_on:
                self.pump_is_on = False
                check_at = now + self.cfg.pump_check_delay_s
                self.pending_pump_check = (check_at, self.moisture_at_pump_on)
        return []

    def handle_telemetry(
        self,
        data: dict[str, Any],
        now_monotonic: float | None = None,
        now_epoch_ms: int | None = None,
    ) -> list[dict[str, Any]]:
        now = time.monotonic() if now_monotonic is None else now_monotonic
        self.last_telemetry_at = now
        events: list[dict[str, Any]] = []

        soil_raw_val = data.get("soil_raw")
        soil_moisture_val = data.get("soil_moisture")

        # 1. Sensor fault checks on soil_raw
        fault_msg: str | None = None
        if soil_raw_val is not None:
            raw_int = int(soil_raw_val)
            self.raw_window.append(raw_int)
            if raw_int <= self.cfg.soil_raw_min or raw_int >= self.cfg.soil_raw_max:
                fault_msg = (
                    f"soil_raw={raw_int} out of valid range "
                    f"({self.cfg.soil_raw_min}..{self.cfg.soil_raw_max})"
                )
            elif (
                len(self.raw_window) == self.cfg.stuck_window
                and len(set(self.raw_window)) == 1
            ):
                fault_msg = (
                    f"soil_raw stuck at {raw_int} for "
                    f"{self.cfg.stuck_window} consecutive samples"
                )

        if fault_msg is not None:
            if VERBOSE:
                print(f"[AI] {fault_msg} -> sensor_fault (reading not valid, model skipped)", flush=True)
            ev = self._emit_if_allowed(
                "sensor_fault", "critical", fault_msg, now, now_epoch_ms
            )
            if ev is not None:
                events.append(ev)
            return events

        # 2. ML & statistical anomaly detection on valid readings
        if soil_moisture_val is None:
            return events

        soil_pct = float(soil_moisture_val)
        self.last_soil_moisture = soil_pct

        air_temp = data.get("air_temperature")
        air_hum = data.get("air_humidity")

        anomaly_reasons: list[str] = []
        z = None

        if len(self.moisture_window) >= 10:
            arr = np.asarray(self.moisture_window, dtype=float)
            std = float(np.std(arr))
            if std > 0.5:
                z = abs(soil_pct - float(np.mean(arr))) / std
                if z > self.cfg.zscore_threshold:
                    anomaly_reasons.append(f"z-score={z:.2f} > {self.cfg.zscore_threshold}")

        self.moisture_window.append(soil_pct)

        if air_temp is not None and air_hum is not None:
            x = np.array([[soil_pct, float(air_temp), float(air_hum)]], dtype=float)
            score = float(self.models["full"].decision_function(x)[0])
            if score < self.cfg.iforest_threshold:
                anomaly_reasons.append(
                    f"IsolationForest score={score:.3f} "
                    f"(soil={soil_pct:.1f}%, temp={float(air_temp):.1f}C, hum={float(air_hum):.1f}%)"
                )
        else:
            x = np.array([[soil_pct]], dtype=float)
            score = float(self.models["soil"].decision_function(x)[0])
            if score < self.cfg.iforest_threshold:
                anomaly_reasons.append(
                    f"IsolationForest score={score:.3f} (soil={soil_pct:.1f}%)"
                )

        if VERBOSE:
            # One line per reading so the model's decision is visible (AI_VERBOSE=1).
            temp_txt = f"{float(air_temp):.1f}C" if air_temp is not None else "-"
            hum_txt = f"{float(air_hum):.1f}%" if air_hum is not None else "-"
            z_txt = f"{z:.2f}" if z is not None else "-"
            verdict = "ANOMALY" if anomaly_reasons else "normal"
            print(
                f"[AI] soil={soil_pct:.1f}% temp={temp_txt} hum={hum_txt} "
                f"iforest={score:+.3f} (limit {self.cfg.iforest_threshold:+.3f}) "
                f"z={z_txt} (limit {self.cfg.zscore_threshold:.1f}) -> {verdict}",
                flush=True,
            )

        if anomaly_reasons:
            ev = self._emit_if_allowed(
                "anomaly",
                "warning",
                "Abnormal condition: " + "; ".join(anomaly_reasons),
                now,
                now_epoch_ms,
            )
            if ev is not None:
                events.append(ev)

        return events

    def check_timeouts(
        self, now_monotonic: float | None = None, now_epoch_ms: int | None = None
    ) -> list[dict[str, Any]]:
        now = time.monotonic() if now_monotonic is None else now_monotonic
        events: list[dict[str, Any]] = []

        elapsed_rx = now - self.last_telemetry_at
        if elapsed_rx > self.cfg.telemetry_timeout_s:
            ev = self._emit_if_allowed(
                "sensor_fault",
                "critical",
                f"No telemetry received for {int(elapsed_rx)} s "
                f"(> {int(self.cfg.telemetry_timeout_s)} s)",
                now,
                now_epoch_ms,
            )
            if ev is not None:
                events.append(ev)

        if self.pending_pump_check is not None:
            check_at, moisture_before = self.pending_pump_check
            if now >= check_at:
                self.pending_pump_check = None
                if (
                    moisture_before is not None
                    and self.last_soil_moisture is not None
                ):
                    gain = self.last_soil_moisture - moisture_before
                    if gain < self.cfg.pump_min_gain_pct:
                        ev = self._emit_if_allowed(
                            "pump_no_effect",
                            "warning",
                            f"Pump ran but soil_moisture changed by {gain:+.1f}% "
                            f"(< {self.cfg.pump_min_gain_pct:.1f}% after "
                            f"{int(self.cfg.pump_check_delay_s)} s)",
                            now,
                            now_epoch_ms,
                        )
                        if ev is not None:
                            events.append(ev)

        return events


def run_service() -> None:
    load_dotenv(DEFAULT_ENV_PATH)

    mqtt_host = os.getenv("MQTT_HOST", "127.0.0.1")
    mqtt_port = _env_int("MQTT_PORT", 1883)
    mqtt_user = os.getenv("MQTT_USERNAME", "")
    mqtt_pass = os.getenv("MQTT_PASSWORD", "")

    cfg = load_config_from_env()
    monitor = GardenAnomalyMonitor(config=cfg)
    lock = threading.Lock()
    stop_event = threading.Event()

    def publish_events(client: mqtt.Client, events: list[dict[str, Any]]) -> None:
        for ev in events:
            payload = json.dumps(ev)
            client.publish(EVENTS_TOPIC, payload, qos=1)
            print(f"[EVENT] {payload}", flush=True)

    def on_connect(
        client: mqtt.Client,
        userdata: Any,
        flags: mqtt.ConnectFlags,
        reason_code: mqtt.ReasonCode,
        properties: mqtt.Properties | None,
    ) -> None:
        if reason_code == 0:
            print(f"[AI] Connected to MQTT {mqtt_host}:{mqtt_port}", flush=True)
            client.subscribe([(TELEMETRY_TOPIC, 1), (PUMP_STATE_TOPIC, 1)])
        else:
            print(f"[AI] MQTT connection failed: {reason_code}", file=sys.stderr, flush=True)

    def on_message(
        client: mqtt.Client, userdata: Any, msg: mqtt.MQTTMessage
    ) -> None:
        raw_payload = msg.payload.decode("utf-8", errors="replace")
        with lock:
            if msg.topic == TELEMETRY_TOPIC:
                try:
                    data = json.loads(raw_payload)
                except json.JSONDecodeError:
                    print(f"[WARN] Invalid JSON on {msg.topic}: {raw_payload}", flush=True)
                    return
                if not isinstance(data, dict):
                    return
                events = monitor.handle_telemetry(data)
                publish_events(client, events)
            elif msg.topic == PUMP_STATE_TOPIC:
                events = monitor.handle_pump_state(raw_payload)
                publish_events(client, events)

    client = mqtt.Client(
        mqtt.CallbackAPIVersion.VERSION2,
        client_id="garden_ai_service",
    )
    if mqtt_user:
        client.username_pw_set(mqtt_user, mqtt_pass)
    client.on_connect = on_connect
    client.on_message = on_message

    def _handle_signal(signum: int, frame: Any) -> None:
        stop_event.set()

    signal.signal(signal.SIGINT, _handle_signal)
    signal.signal(signal.SIGTERM, _handle_signal)

    client.connect(mqtt_host, mqtt_port, keepalive=60)
    client.loop_start()
    print("[AI] Monitoring started. Press Ctrl+C to stop.", flush=True)

    try:
        while not stop_event.is_set():
            with lock:
                events = monitor.check_timeouts()
                publish_events(client, events)
            stop_event.wait(1.0)
    finally:
        client.loop_stop()
        client.disconnect()
        print("[AI] Stopped.", flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description="Smart Mini Garden AI Event Service")
    parser.add_argument(
        "--train",
        type=Path,
        default=None,
        help="Train IsolationForest model from a normal telemetry CSV file and exit.",
    )
    args = parser.parse_args()

    if args.train is not None:
        train_from_csv(args.train)
        return

    run_service()


if __name__ == "__main__":
    main()
