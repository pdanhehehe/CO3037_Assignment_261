const byId = (id) => document.getElementById(id);
const display = (value, suffix = "") => value === null || value === undefined || value === "" ? "--" : `${value}${suffix}`;

function setConnection(connected, label) {
  byId("status-dot").className = `dot ${connected ? "ok" : "bad"}`;
  byId("connection-text").textContent = label;
}

async function loadStatus() {
  try {
    const response = await fetch("/api/status", { cache: "no-store" });
    if (!response.ok) throw new Error("status request failed");
    const state = await response.json();
    const telemetry = state.telemetry || {};
    const hubOnline = state.node_hub_status === "online";

    setConnection(state.mqtt_connected && hubOnline, state.mqtt_connected ? (hubOnline ? "Đang hoạt động" : "Hub chưa online") : "Mất kết nối MQTT");
    byId("soil").textContent = display(telemetry.soil_moisture, "%");
    byId("temperature").textContent = display(telemetry.air_temperature, " °C");
    byId("humidity").textContent = display(telemetry.air_humidity, "%");
    byId("ble").textContent = telemetry.ble_connected === 1 ? "Đã kết nối" : telemetry.ble_connected === 0 ? "Mất kết nối" : "--";
    byId("ble-seq").textContent = `ble_seq · ${display(telemetry.ble_seq)}`;
    byId("pump").textContent = state.pump || "unknown";
    byId("hub-status").textContent = state.node_hub_status || "unknown";
    byId("seq").textContent = display(telemetry.seq);
    byId("mqtt-status").textContent = state.mqtt_connected ? "connected" : "disconnected";
    byId("updated").textContent = state.last_message_at ? `Cập nhật ${new Date(state.last_message_at).toLocaleTimeString()}` : "Đang chờ telemetry";
    byId("last-seen").textContent = state.last_message_at ? `Nhận gần nhất ${new Date(state.last_message_at).toLocaleTimeString()}` : "";
  } catch {
    setConnection(false, "Không đọc được trạng thái");
  }
}

async function setPump(state) {
  const buttons = [byId("pump-on"), byId("pump-off")];
  const message = byId("message");
  buttons.forEach((button) => { button.disabled = true; });
  message.className = "message";
  message.textContent = "Đang gửi lệnh…";
  try {
    const response = await fetch("/api/pump", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ state }),
    });
    const result = await response.json();
    if (!response.ok) throw new Error(result.error || "Không gửi được lệnh");
    message.className = "message success";
    message.textContent = `Đã gửi lệnh ${state}; chờ relay xác nhận trạng thái.`;
  } catch (error) {
    message.className = "message error";
    message.textContent = error.message || "Không kết nối được tới máy chủ.";
  } finally {
    buttons.forEach((button) => { button.disabled = false; });
  }
}

byId("pump-on").addEventListener("click", () => setPump("ON"));
byId("pump-off").addEventListener("click", () => setPump("OFF"));
loadStatus();
window.setInterval(loadStatus, 2000);
