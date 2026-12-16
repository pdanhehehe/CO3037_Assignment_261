"""Vietnamese garden assistant with local MQTT tools (N01)."""

import json
import logging
import os
import re
import threading
import time
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen

import paho.mqtt.client as mqtt
from dotenv import load_dotenv

load_dotenv(Path(__file__).resolve().parents[1] / ".env")

MQTT_HOST = os.getenv("MQTT_HOST", "localhost")
MQTT_PORT = int(os.getenv("MQTT_PORT", "1883"))
MQTT_USERNAME = os.getenv("MQTT_USERNAME") or None
MQTT_PASSWORD = os.getenv("MQTT_PASSWORD") or None
LLM_PROVIDER = os.getenv("LLM_PROVIDER", "").strip().lower()
GEMINI_API_KEY = os.getenv("GEMINI_API_KEY", "").strip()
GEMINI_MODEL = os.getenv("GEMINI_MODEL", "gemini-3.8-flash").strip()
OLLAMA_URL = os.getenv("OLLAMA_URL", "http://localhost:11434").rstrip("/")
OLLAMA_MODEL = os.getenv("OLLAMA_MODEL", "").strip()
SOIL_DRY_THRESHOLD_PERCENT = float(os.getenv("SOIL_DRY_THRESHOLD_PERCENT", "30"))

PUMP_COMMAND_TOPIC = "cmnd/garden_relay/POWER1"
SUBSCRIPTIONS = [
    ("garden/node_garden/telemetry", 1),
    ("garden/node_hub/availability", 1),
    ("stat/garden_relay/POWER1", 1),
    ("tele/garden_relay/LWT", 1),
]

SYSTEM_PROMPT = (
    "You are the virtual assistant for a smart mini garden. Reply briefly in the user's language, "
    "Vietnamese by default. Use get_garden_state for questions about readings or device status; "
    "never invent missing readings. Only the soil moisture value below "
    f"{SOIL_DRY_THRESHOLD_PERCENT:g}% counts as dry. For a conditional request such as "
    "'if the soil is dry, water it', read the state first and call set_pump(on=true) only if "
    "the latest soil value is present and below that threshold. Call set_pump only when the "
    "user clearly asked for pump control. The tool can control the pump only."
)

# The providers use their native function-call format but share these definitions.
TOOLS = [
    {
        "name": "get_garden_state",
        "description": "Get the latest soil and air readings, pump state and device availability.",
        "parameters": {"type": "object", "properties": {}},
    },
    {
        "name": "set_pump",
        "description": "Switch the garden pump on or off. Use only when the user explicitly asks.",
        "parameters": {
            "type": "object",
            "properties": {"on": {"type": "boolean", "description": "True to turn on, false to turn off."}},
            "required": ["on"],
        },
    },
]
OLLAMA_TOOLS = [{"type": "function", "function": tool} for tool in TOOLS]
GEMINI_TOOLS = [{"type": "function", **tool} for tool in TOOLS]

log = logging.getLogger("garden-assistant")
state_lock = threading.Lock()
state = {
    "broker_connected": False,
    "telemetry": {},
    "telemetry_received_at": None,
    "pump": "UNKNOWN",
    "node_hub_status": "UNKNOWN",
    "relay_status": "UNKNOWN",
}
mqtt_client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="garden-assistant")


def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code.is_failure:
        log.error("local broker connection refused: %s", reason_code)
        return
    with state_lock:
        state["broker_connected"] = True
    client.subscribe(SUBSCRIPTIONS)


def on_disconnect(client, userdata, disconnect_flags, reason_code, properties):
    with state_lock:
        state["broker_connected"] = False


def on_message(client, userdata, msg):
    text = msg.payload.decode("utf-8", errors="replace").strip()
    with state_lock:
        if msg.topic == "garden/node_garden/telemetry":
            try:
                value = json.loads(text)
                if isinstance(value, dict):
                    state["telemetry"] = value
                    state["telemetry_received_at"] = time.time()
                else:
                    log.warning("expected JSON object on %s", msg.topic)
            except json.JSONDecodeError:
                log.warning("invalid JSON on %s: %s", msg.topic, text)
        elif msg.topic == "stat/garden_relay/POWER1":
            state["pump"] = text.upper()
        elif msg.topic == "tele/garden_relay/LWT":
            state["relay_status"] = text.lower()
        elif msg.topic == "garden/node_hub/availability":
            state["node_hub_status"] = text.lower()


def get_garden_state() -> dict:
    with state_lock:
        telemetry = dict(state["telemetry"])
        received_at = state["telemetry_received_at"]
        snapshot = {key: state[key] for key in ("broker_connected", "pump", "node_hub_status", "relay_status")}
    age_seconds = max(0, round(time.time() - received_at)) if received_at is not None else None
    return {
        "soil_moisture_percent": telemetry.get("soil_moisture"),
        "soil_raw": telemetry.get("soil_raw"),
        "air_temperature_c": telemetry.get("air_temperature"),
        "air_humidity_percent": telemetry.get("air_humidity"),
        "ble_connected": telemetry.get("ble_connected"),
        "reading_age_seconds": age_seconds,
        "soil_dry_threshold_percent": SOIL_DRY_THRESHOLD_PERCENT,
        "pump": snapshot["pump"],
        "node_hub_status": snapshot["node_hub_status"],
        "relay_status": snapshot["relay_status"],
        "broker_connected": snapshot["broker_connected"],
    }


def set_pump(on: bool) -> dict:
    if not isinstance(on, bool):
        return {"error": "on must be a boolean"}
    if not mqtt_client.is_connected():
        return {"error": "local broker not connected"}
    command = "ON" if on else "OFF"
    info = mqtt_client.publish(PUMP_COMMAND_TOPIC, command, qos=1, retain=False)
    if info.rc != mqtt.MQTT_ERR_SUCCESS:
        return {"error": "local broker publish failed"}
    log.info("COMMAND pump %s -> %s", command, PUMP_COMMAND_TOPIC)
    return {"device": "pump", "sent": command}


def execute_tool(name: str, args: dict) -> dict:
    """Run one allow-listed local tool selected by the model."""
    try:
        if name == "get_garden_state":
            return get_garden_state()
        if name == "set_pump":
            return set_pump(args.get("on"))
        return {"error": f"unknown tool {name}"}
    except Exception as exc:  # return tool failures to the model instead of stopping the session
        log.exception("tool %s failed", name)
        return {"error": str(exc)}


class ToolSession:
    """Enforce user intent and fresh-state checks around model-requested actions."""

    _CONTROL_WORDS = re.compile(
        r"\b(?:bật\s+(?:máy\s+)?bơm|mở\s+(?:máy\s+)?bơm|tắt\s+(?:máy\s+)?bơm|"
        r"dừng\s+(?:máy\s+)?bơm|khởi động\s+(?:máy\s+)?bơm|bơm\s+giúp|"
        r"tưới\s+(?:(?:cây|vườn|nước|cho\s+cây|cho\s+vườn)\s+)?(?:giúp|giùm|đi|nhé|nha|luôn)|"
        r"(?:turn|switch)\s+(?:the\s+)?pump\s+(?:on|off)|"
        r"(?:turn|switch)\s+(?:on|off)\s+(?:the\s+)?pump|"
        r"water\s+(?:it|the\s+garden|the\s+plants)|water\s+please|"
        r"(?:start|stop)\s+the\s+pump)\b",
        re.IGNORECASE,
    )
    _NEGATION_PREFIX = re.compile(r"(?:đừng|không|khong|don['’]t|do not|not|never|khỏi)\s*$", re.IGNORECASE)
    _CONDITIONAL_WORDS = re.compile(r"\b(nếu|if|unless|trường hợp|when|khi)\b", re.IGNORECASE)

    def __init__(self, question):
        self.question = question
        matches = list(self._CONTROL_WORDS.finditer(question))
        self.control_requested = any(
            not self._NEGATION_PREFIX.search(question[max(0, match.start() - 24):match.start()])
            for match in matches
        )
        self.conditional = bool(self._CONDITIONAL_WORDS.search(question)) and self.control_requested
        self.last_state = None

    def run(self, name, arguments):
        args = arguments if isinstance(arguments, dict) else {}
        if name == "get_garden_state":
            result = get_garden_state()
            self.last_state = result
        elif name == "set_pump":
            if not self.control_requested:
                result = {"error": "pump control requires an explicit request from the user"}
            elif self.conditional:
                moisture = (self.last_state or {}).get("soil_moisture_percent")
                age = (self.last_state or {}).get("reading_age_seconds")
                if self.last_state is None:
                    result = {"error": "read garden state before a conditional pump command"}
                elif not isinstance(moisture, (int, float)) or age is None or age > 60:
                    result = {"error": "conditional pump control needs a fresh soil-moisture reading"}
                elif args.get("on") is True and moisture >= SOIL_DRY_THRESHOLD_PERCENT:
                    result = {"error": "soil is not below the configured dry threshold; pump command refused"}
                else:
                    result = set_pump(args.get("on"))
            else:
                result = set_pump(args.get("on"))
        else:
            result = {"error": f"unknown tool {name}"}
        log.info("LLM_TOOL name=%s args=%s result=%s", name,
                 json.dumps(args, ensure_ascii=False), json.dumps(result, ensure_ascii=False))
        return result


def _run_tool_call(name, arguments, session):
    args = arguments if isinstance(arguments, dict) else {}
    return args, session.run(name, args)


def _post_json(url: str, payload: dict, headers: dict | None = None, timeout: int = 90) -> dict:
    request_headers = {"Content-Type": "application/json", **(headers or {})}
    data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
    # 429 and 503 ("high demand") are temporary on the hosted API: retry with a short backoff.
    for attempt in range(3):
        request = Request(url, data=data, headers=request_headers, method="POST")
        try:
            with urlopen(request, timeout=timeout) as response:
                body = response.read().decode("utf-8")
            break
        except HTTPError as exc:
            detail = exc.read().decode("utf-8", errors="replace")
            if exc.code in (429, 503) and attempt < 2:
                log.warning("LLM HTTP %s, retrying in %s s", exc.code, 2 * (attempt + 1))
                time.sleep(2 * (attempt + 1))
                continue
            raise RuntimeError(f"LLM HTTP {exc.code}: {detail}") from exc
        except (URLError, TimeoutError) as exc:
            raise RuntimeError(f"LLM request failed: {exc}") from exc
    try:
        value = json.loads(body)
    except json.JSONDecodeError as exc:
        raise RuntimeError("LLM returned invalid JSON") from exc
    if not isinstance(value, dict):
        raise RuntimeError("LLM returned an unexpected response")
    return value


def _gemini_output_text(interaction: dict) -> str:
    if isinstance(interaction.get("output_text"), str) and interaction["output_text"].strip():
        return interaction["output_text"].strip()
    parts = []
    for step in interaction.get("steps", []):
        if step.get("type") == "model_output":
            for item in step.get("content", []):
                if item.get("type") == "text" and isinstance(item.get("text"), str):
                    parts.append(item["text"])
    return "\n".join(parts).strip()


def _ask_gemini(question: str) -> str:
    if not GEMINI_API_KEY:
        raise RuntimeError("Set GEMINI_API_KEY in gateway/.env")
    url = "https://generativelanguage.googleapis.com/v1beta/interactions"
    headers = {"x-goog-api-key": GEMINI_API_KEY}
    session = ToolSession(question)
    payload = {
        "model": GEMINI_MODEL,
        "input": question,
        "system_instruction": SYSTEM_PROMPT,
        "tools": GEMINI_TOOLS,
    }

    for _ in range(6):
        interaction = _post_json(url, payload, headers)
        calls = [step for step in interaction.get("steps", []) if step.get("type") == "function_call"]
        if not calls:
            answer = _gemini_output_text(interaction)
            if not answer:
                raise RuntimeError("Gemini returned no answer text")
            return answer
        interaction_id = interaction.get("id")
        if not interaction_id:
            raise RuntimeError("Gemini tool-call response has no interaction id")
        results = []
        for call in calls:
            name = call.get("name", "")
            args, result = _run_tool_call(name, call.get("arguments", {}), session)
            call_id = call.get("id")
            if not call_id:
                raise RuntimeError(f"Gemini tool call {name} has no call id")
            results.append({
                "type": "function_result",
                "name": name,
                "call_id": call_id,
                "result": [{"type": "text", "text": json.dumps(result, ensure_ascii=False)}],
            })
        payload = {
            "model": GEMINI_MODEL,
            "previous_interaction_id": interaction_id,
            "input": results,
            "system_instruction": SYSTEM_PROMPT,
            "tools": GEMINI_TOOLS,
        }
    raise RuntimeError("Gemini exceeded the maximum number of tool-call rounds")


def _ollama_chat_endpoint() -> str:
    return OLLAMA_URL if OLLAMA_URL.endswith("/api/chat") else f"{OLLAMA_URL}/api/chat"


def _ask_ollama(question: str) -> str:
    if not OLLAMA_MODEL:
        raise RuntimeError("Set OLLAMA_MODEL in gateway/.env")
    messages = [
        {"role": "system", "content": SYSTEM_PROMPT},
        {"role": "user", "content": question},
    ]
    session = ToolSession(question)
    for _ in range(6):
        response = _post_json(_ollama_chat_endpoint(), {
            "model": OLLAMA_MODEL,
            "messages": messages,
            "tools": OLLAMA_TOOLS,
            "stream": False,
        })
        assistant_message = response.get("message", {})
        if not isinstance(assistant_message, dict):
            raise RuntimeError("Ollama returned an unexpected message")
        calls = assistant_message.get("tool_calls") or []
        if not calls:
            answer = assistant_message.get("content", "").strip()
            if not answer:
                raise RuntimeError("Ollama returned no answer text")
            return answer
        messages.append(assistant_message)
        for call in calls:
            function = call.get("function", {})
            name = function.get("name", "")
            args, result = _run_tool_call(name, function.get("arguments", {}), session)
            del args
            messages.append({
                "role": "tool",
                "tool_name": name,
                "content": json.dumps(result, ensure_ascii=False),
            })
    raise RuntimeError("Ollama exceeded the maximum number of tool-call rounds")


def ask_llm(question: str) -> str:
    if LLM_PROVIDER == "gemini":
        return _ask_gemini(question)
    if LLM_PROVIDER == "ollama":
        return _ask_ollama(question)
    raise RuntimeError("Choose LLM_PROVIDER=gemini or LLM_PROVIDER=ollama in gateway/.env")


HELP = """Lệnh:
  /state       xem dữ liệu vườn mà trợ lý nhận được
  /pump on     bật bơm qua MQTT cục bộ
  /pump off    tắt bơm qua MQTT cục bộ
  /quit        thoát
Các câu hỏi thông thường được gửi tới LLM đã cấu hình."""


def console_loop():
    print(HELP)
    while True:
        try:
            line = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if not line:
            continue
        if line == "/quit":
            break
        if line == "/state":
            print(json.dumps(get_garden_state(), ensure_ascii=False, indent=2))
            continue
        if line.startswith("/"):
            parts = line[1:].split()
            if len(parts) == 2 and parts[0] == "pump" and parts[1].lower() in ("on", "off"):
                print(json.dumps(set_pump(parts[1].lower() == "on"), ensure_ascii=False))
            else:
                print(HELP)
            continue
        try:
            print(ask_llm(line))
        except RuntimeError as exc:
            print(f"[Trợ lý] {exc}")


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(levelname)s %(message)s")
    if MQTT_USERNAME:
        mqtt_client.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD)
    mqtt_client.on_connect = on_connect
    mqtt_client.on_disconnect = on_disconnect
    mqtt_client.on_message = on_message
    mqtt_client.connect_async(MQTT_HOST, MQTT_PORT, keepalive=60)
    mqtt_client.loop_start()
    for _ in range(50):
        if mqtt_client.is_connected():
            break
        time.sleep(0.1)
    else:
        log.warning("local broker %s:%s is not reachable; pump commands are refused", MQTT_HOST, MQTT_PORT)
    time.sleep(0.5)  # allow retained pump and availability states to arrive
    try:
        console_loop()
    finally:
        mqtt_client.loop_stop()
        mqtt_client.disconnect()


if __name__ == "__main__":
    main()
