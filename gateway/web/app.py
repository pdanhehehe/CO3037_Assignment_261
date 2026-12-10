"""Local monitoring and control dashboard for the Smart Mini Garden."""

from __future__ import annotations

import json
import logging
import os
import threading
import time
from datetime import datetime, timezone
from typing import Any

import paho.mqtt.client as mqtt
from flask import Flask, jsonify, render_template, request

APP = Flask(__name__)
logging.basicConfig(level=os.getenv("LOG_LEVEL", "INFO"))
LOG = logging.getLogger("garden-web")

BROKER_HOST = os.getenv("MQTT_HOST", "127.0.0.1")
BROKER_PORT = int(os.getenv("MQTT_PORT", "1883"))
BROKER_USER = os.getenv("MQTT_USERNAME", "")
BROKER_PASSWORD = os.getenv("MQTT_PASSWORD", "")
MQTT_KEEPALIVE = int(os.getenv("MQTT_KEEPALIVE", "30"))

TELEMETRY_TOPIC = "garden/node_garden/telemetry"
HUB_AVAILABILITY_TOPIC = "garden/node_hub/availability"
PUMP_COMMAND_TOPIC = "cmnd/garden_relay/POWER1"
PUMP_STATE_TOPIC = "stat/garden_relay/POWER1"
RELAY_STATE_TOPIC = "tele/garden_relay/STATE"

_lock = threading.Lock()
_state: dict[str, Any] = {
    "telemetry": {},
    "relay": {},
    "pump": "unknown",
    "node_hub_status": "unknown",
    "mqtt_connected": False,
    "last_message_at": None,
}


def _mqtt_connected(client: mqtt.Client, userdata: Any, flags: Any, reason_code: Any, properties: Any = None) -> None:
    connected = int(reason_code) == 0
    with _lock:
        _state["mqtt_connected"] = connected
    if not connected:
        LOG.error("MQTT connection refused: %s", reason_code)
        return
    LOG.info("Connected to MQTT broker %s:%s", BROKER_HOST, BROKER_PORT)
    for topic in (TELEMETRY_TOPIC, HUB_AVAILABILITY_TOPIC, PUMP_STATE_TOPIC, RELAY_STATE_TOPIC):
        client.subscribe(topic, qos=0)


def _mqtt_disconnected(client: mqtt.Client, userdata: Any, disconnect_flags: Any, reason_code: Any, properties: Any = None) -> None:
    with _lock:
        _state["mqtt_connected"] = False
    if int(reason_code) != 0:
        LOG.warning("MQTT disconnected: %s", reason_code)


def _on_message(client: mqtt.Client, userdata: Any, message: mqtt.MQTTMessage) -> None:
    text = message.payload.decode("utf-8", errors="replace").strip()
    now = datetime.now(timezone.utc).isoformat()
    try:
        if message.topic == TELEMETRY_TOPIC:
            payload = json.loads(text)
            if not isinstance(payload, dict):
                raise ValueError("telemetry payload must be a JSON object")
            with _lock:
                _state["telemetry"] = payload
                _state["last_message_at"] = now
        elif message.topic == HUB_AVAILABILITY_TOPIC:
            with _lock:
                _state["node_hub_status"] = text.lower()
        elif message.topic == PUMP_STATE_TOPIC:
            with _lock:
                _state["pump"] = text.upper()
        elif message.topic == RELAY_STATE_TOPIC:
            payload = json.loads(text)
            if not isinstance(payload, dict):
                raise ValueError("relay state must be a JSON object")
            with _lock:
                _state["relay"] = payload
                power = payload.get("POWER1")
                if isinstance(power, str):
                    _state["pump"] = power.upper()
                _state["last_message_at"] = now
    except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as exc:
        LOG.warning("Ignoring invalid MQTT payload on %s: %s", message.topic, exc)


def _build_mqtt_client() -> mqtt.Client:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="garden-local-web")
    if BROKER_USER:
        client.username_pw_set(BROKER_USER, BROKER_PASSWORD or None)
    client.on_connect = _mqtt_connected
    client.on_disconnect = _mqtt_disconnected
    client.on_message = _on_message
    client.reconnect_delay_set(min_delay=1, max_delay=30)
    return client


MQTT_CLIENT = _build_mqtt_client()


@APP.get("/")
def index():
    return render_template("index.html")


@APP.get("/api/status")
def status():
    with _lock:
        result = dict(_state)
        result["telemetry"] = dict(_state["telemetry"])
        result["relay"] = dict(_state["relay"])
    return jsonify(result)


@APP.post("/api/pump")
def set_pump():
    body = request.get_json(silent=True)
    state = body.get("state") if isinstance(body, dict) else None
    if state not in ("ON", "OFF"):
        return jsonify(ok=False, error="state must be ON or OFF"), 400
    with _lock:
        connected = _state["mqtt_connected"]
    if not connected:
        return jsonify(ok=False, error="MQTT broker is not connected"), 503
    info = MQTT_CLIENT.publish(PUMP_COMMAND_TOPIC, state, qos=0, retain=False)
    if info.rc != mqtt.MQTT_ERR_SUCCESS:
        return jsonify(ok=False, error="Could not queue MQTT command"), 503
    return jsonify(ok=True, requested_state=state), 202


def _start_mqtt() -> None:
    while True:
        try:
            MQTT_CLIENT.connect(BROKER_HOST, BROKER_PORT, MQTT_KEEPALIVE)
            MQTT_CLIENT.loop_forever(retry_first_connection=True)
        except (OSError, mqtt.MQTTException) as exc:
            LOG.warning("MQTT unavailable (%s); retrying in 3 seconds", exc)
            time.sleep(3)


if __name__ == "__main__":
    threading.Thread(target=_start_mqtt, name="mqtt-client", daemon=True).start()
    APP.run(host=os.getenv("WEB_HOST", "0.0.0.0"), port=int(os.getenv("WEB_PORT", "5000")), debug=False)
