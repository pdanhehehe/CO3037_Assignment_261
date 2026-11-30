"""Local garden monitoring and pump control (T10).

This service only connects to the LAN Mosquitto broker. It does not depend on
CoreIOT or an Internet connection for readings or pump commands.
"""

import json
import logging
import os
import threading
from datetime import datetime, timezone
from pathlib import Path

import paho.mqtt.client as mqtt
from dotenv import load_dotenv
from flask import Flask, jsonify, render_template, request

load_dotenv(Path(__file__).resolve().parents[1] / ".env")

MQTT_HOST = os.getenv("MQTT_HOST", "localhost")
MQTT_PORT = int(os.getenv("MQTT_PORT", "1883"))
MQTT_USERNAME = os.getenv("MQTT_USERNAME") or None
MQTT_PASSWORD = os.getenv("MQTT_PASSWORD") or None
WEB_HOST = os.getenv("WEB_HOST", "0.0.0.0")
WEB_PORT = int(os.getenv("WEB_PORT", "5000"))

SUBSCRIPTIONS = [
    ("garden/node_garden/telemetry", 1),
    ("garden/node_hub/availability", 1),
    ("stat/garden_relay/POWER1", 1),
    ("tele/garden_relay/LWT", 1),
    ("garden/ai/events", 1),
]
PUMP_COMMAND_TOPIC = "cmnd/garden_relay/POWER1"

log = logging.getLogger("garden-web")
state_lock = threading.Lock()
state = {
    "broker_connected": False,
    "telemetry": {},
    "telemetry_received_at": None,
    "pump": "UNKNOWN",
    "node_hub_status": "UNKNOWN",
    "relay_status": "UNKNOWN",
    "last_event": None,
}

app = Flask(__name__, template_folder="templates")
mqtt_client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="garden-web")


def _decode_object(raw: str, topic: str):
    try:
        value = json.loads(raw)
    except json.JSONDecodeError:
        log.warning("invalid JSON on %s: %s", topic, raw)
        return None
    if not isinstance(value, dict):
        log.warning("expected a JSON object on %s", topic)
        return None
    return value


def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code.is_failure:
        log.error("local broker connection refused: %s", reason_code)
        return
    with state_lock:
        state["broker_connected"] = True
    client.subscribe(SUBSCRIPTIONS)
    log.info("connected to local MQTT broker %s:%s", MQTT_HOST, MQTT_PORT)


def on_disconnect(client, userdata, disconnect_flags, reason_code, properties):
    with state_lock:
        state["broker_connected"] = False
    log.warning("local MQTT broker disconnected: %s", reason_code)


def on_message(client, userdata, msg):
    text = msg.payload.decode("utf-8", errors="replace").strip()
    with state_lock:
        if msg.topic == "garden/node_garden/telemetry":
            value = _decode_object(text, msg.topic)
            if value is not None:
                state["telemetry"] = value
                state["telemetry_received_at"] = datetime.now(timezone.utc).isoformat(timespec="seconds")
        elif msg.topic == "garden/node_hub/availability":
            state["node_hub_status"] = text.lower()
        elif msg.topic == "stat/garden_relay/POWER1":
            state["pump"] = text.upper()
        elif msg.topic == "tele/garden_relay/LWT":
            state["relay_status"] = text.lower()
        elif msg.topic == "garden/ai/events":
            value = _decode_object(text, msg.topic)
            state["last_event"] = value if value is not None else {"message": text}


@app.get("/")
def index():
    return render_template("index.html")


@app.get("/api/state")
def get_state():
    with state_lock:
        snapshot = dict(state)
        snapshot["telemetry"] = dict(state["telemetry"])
        if isinstance(state["last_event"], dict):
            snapshot["last_event"] = dict(state["last_event"])
    return jsonify(snapshot)


@app.post("/api/pump")
def set_pump():
    body = request.get_json(silent=True)
    value = str((body or {}).get("state", "")).upper() if isinstance(body, dict) else ""
    if value not in ("ON", "OFF"):
        return jsonify({"error": "state must be ON or OFF"}), 400
    if not mqtt_client.is_connected():
        return jsonify({"error": "local MQTT broker not connected"}), 503

    info = mqtt_client.publish(PUMP_COMMAND_TOPIC, value, qos=1, retain=False)
    if info.rc != mqtt.MQTT_ERR_SUCCESS:
        return jsonify({"error": "local MQTT publish failed"}), 503
    log.info("pump command=%s topic=%s", value, PUMP_COMMAND_TOPIC)
    return jsonify({"ok": True, "state": value})


def start_mqtt():
    if MQTT_USERNAME:
        mqtt_client.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD)
    mqtt_client.on_connect = on_connect
    mqtt_client.on_disconnect = on_disconnect
    mqtt_client.on_message = on_message
    mqtt_client.connect_async(MQTT_HOST, MQTT_PORT, keepalive=60)
    mqtt_client.loop_start()


def stop_mqtt():
    if mqtt_client.is_connected():
        mqtt_client.disconnect()
    mqtt_client.loop_stop()


if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(levelname)s %(message)s")
    start_mqtt()
    try:
        app.run(host=WEB_HOST, port=WEB_PORT, threaded=True, use_reloader=False)
    finally:
        stop_mqtt()
