#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include "BaudStore.h"
#include "VnaLink.h"
#include "page.h"

class WebUi {
public:
  WebUi(VnaLink& vna, UartLog& uart) : vna_(vna), uart_(uart) {}

  void begin() {
    server_.on("/", [this] { server_.send_P(200, "text/html", PAGE); });
    server_.on("/data", [this] { sendData(); });
    server_.on("/log", [this] { sendLog(); });
    server_.on("/status", [this] { sendStatus(); });
    server_.on("/set", HTTP_POST, [this] { applySettings(); });
    server_.on("/baud", HTTP_POST, [this] { applyBaud(); });
    server_.begin();
  }

  void poll() { server_.handleClient(); }

private:
  void sendData() {
    server_.sendHeader("Cache-Control", "no-store");
    server_.send(200, "application/json", vna_.json());
  }

  void sendLog() {
    uint32_t pos = arg("since");
    String text = uart_.readFrom(pos);
    server_.sendHeader("Cache-Control", "no-store");
    server_.sendHeader("X-Pos", String(pos));
    server_.send(200, "text/plain", text);
  }

  void sendStatus() {
    if (server_.hasArg("refresh")) vna_.device().refresh();
    server_.sendHeader("Cache-Control", "no-store");
    server_.send(200, "application/json",
                 String("{") + vna_.device().json() + "\"baud\":" + String(vna_.baud()) +
                 ",\"bridge\":{" + bridgeJson() + "}}");
  }

  String bridgeJson() {
    bool ap = WiFi.getMode() == WIFI_AP;
    String out = field("Mode", ap ? "Access point" : "WiFi client");
    out += "," + field("Network", ap ? String(cfg::AP_SSID) : WiFi.SSID());
    out += "," + field("IP", (ap ? WiFi.softAPIP() : WiFi.localIP()).toString());
    if (!ap) out += "," + field("Signal", String((int)WiFi.RSSI()) + " dBm");
    out += "," + field("Uptime", String(millis() / 1000) + " s");
    out += "," + field("Free memory", String(ESP.getFreeHeap() / 1024) + " KB");
    out += "," + field("Sweep range", String(vna_.start() / 1e6, 3) + " - " + String(vna_.stop() / 1e6, 3) + " MHz");
    out += "," + field("Points", String(vna_.points()));
    out += "," + field("Sweeps", String(vna_.sweeps()));
    out += "," + field("UART timeouts", String(vna_.timeouts()));
    return out;
  }

  String field(const char* name, const String& value) {
    return DeviceInfo::quote(name) + ":" + DeviceInfo::quote(value);
  }

  void applySettings() {
    bool ok = vna_.configure(arg("start"), arg("stop"), arg("n"));
    server_.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "bad range");
  }

  void applyBaud() {
    uint32_t baud = arg("baud");
    bool ok = vna_.setBaud(baud);
    if (ok) BaudStore::save(baud);
    server_.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "bad speed");
  }

  uint32_t arg(const char* name) {
    return strtoul(server_.arg(name).c_str(), nullptr, 10);
  }

  WebServer server_{80};
  VnaLink& vna_;
  UartLog& uart_;
};
