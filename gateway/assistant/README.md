# Garden assistant (N01)

The console assistant reads the local MQTT state cache and exposes two model
tools: `get_garden_state()` and `set_pump(on: bool)`. The model never connects to
MQTT itself. Pump control is limited to `cmnd/garden_relay/POWER1`; fan, light,
and spare relays are not exposed.

## Configure

Use the shared gateway virtual environment and `.env` file described in
[`gateway/README.md`](../README.md). Choose one provider with the team before
the demo:

### Gemini API

```dotenv
LLM_PROVIDER=gemini
GEMINI_API_KEY=your-key
GEMINI_MODEL=gemini-3.8-flash
```

### Ollama

```dotenv
LLM_PROVIDER=ollama
OLLAMA_URL=http://localhost:11434
OLLAMA_MODEL=<model-with-tool-calling-support>
```

Ollama runs locally. The assistant sends the model's tool calls to the local
Python tool layer, then returns tool results for a final answer. Gemini uses
the same local tool layer through function calls. The selected provider/model
may need Internet or a locally downloaded model, respectively. Do not commit
`gateway/.env` or an API key.

Provider references: [Gemini function calling](https://ai.google.dev/gemini-api/docs/function-calling)
and [Ollama tool calling](https://github.com/ollama/ollama/blob/main/docs/capabilities/tool-calling.mdx).

Set `SOIL_DRY_THRESHOLD_PERCENT` to the calibrated dry-soil threshold used by
the group (default `30`). For conditional pump requests, the tool layer requires
a state read during the same turn and refuses ON if the soil reading is missing,
older than 60 seconds, or at/above the configured threshold.

## Run

From the repository root:

```bash
python gateway/assistant/assistant.py
```

Commands that work without an LLM:

```text
/state
/pump on
/pump off
/quit
```

Any other line is sent to the configured provider. Logs include `LLM_TOOL` for
each function call and `COMMAND pump ON/OFF` for each accepted pump command.
If Mosquitto is disconnected, the service refuses commands instead of queuing
them for a later reconnect. Keep the relay board's `PulseTime1` failsafe enabled.

## Evidence

After configuring the broker and provider, record a Vietnamese question that
reads garden state and a clearly requested pump action. Capture the tool-call
log and verify the pump's `POWER1` status from MQTT/the relay board. The
implementation does not itself prove those hardware results.
