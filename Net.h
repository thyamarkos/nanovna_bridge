#pragma once
#include <WiFi.h>
#include <ESPmDNS.h>
#include "config.h"

// Joins the WiFi network; starts an access point only if every attempt fails.
class Net {
public:
  void begin() {
    if (!joinNetwork()) startAp();
    WiFi.setSleep(false);
    MDNS.begin(cfg::HOSTNAME);
  }

  // Prints the URL on IP change and every 30 s (serial monitor may open late).
  void poll() {
    IPAddress ip = ap_ ? WiFi.softAPIP() : WiFi.localIP();
    if (ip == IPAddress()) { last_ = ip; return; }          // link down
    if (ip == last_ && millis() - printedAt_ < 30000) return;
    last_ = ip;
    print(ip);
  }

private:
  static constexpr int ATTEMPTS = 3;

  bool joinNetwork() {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(cfg::HOSTNAME);
    for (int i = 1; i <= ATTEMPTS; i++) {
      Serial.printf("Joining '%s', attempt %d/%d\r\n", cfg::WIFI_SSID, i, ATTEMPTS);
      if (tryOnce()) return true;
    }
    return false;
  }

  bool tryOnce() {
    WiFi.disconnect();
    delay(200);
    WiFi.begin(cfg::WIFI_SSID, cfg::WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < cfg::WIFI_WAIT_MS) delay(200);
    status_ = WiFi.status();
    return status_ == WL_CONNECTED;
  }

  void startAp() {
    diagnose();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(cfg::AP_SSID, cfg::AP_PASS);
    ap_ = true;
  }

  // Is the network visible at all? Tells a bad password from a missing SSID.
  void diagnose() {
    WiFi.disconnect();
    int found = WiFi.scanNetworks();
    snprintf(reason_, sizeof(reason_), "'%s' not seen (%d networks, status %d)",
             cfg::WIFI_SSID, found, status_);
    for (int i = 0; i < found; i++) {
      if (WiFi.SSID(i) != cfg::WIFI_SSID) continue;
      snprintf(reason_, sizeof(reason_), "'%s' seen at %d dBm, ch %d, status %d: check password",
               cfg::WIFI_SSID, (int)WiFi.RSSI(i), (int)WiFi.channel(i), status_);
      break;
    }
    WiFi.scanDelete();
  }

  void print(IPAddress ip) {
    if (ap_) Serial.printf("\r\nAccess point: %s\r\nWiFi failed: %s\r\n", cfg::AP_SSID, reason_);
    else Serial.printf("\r\nConnected to: %s\r\n", cfg::WIFI_SSID);
    Serial.printf("IP:  %s\r\n", ip.toString().c_str());
    Serial.printf("URL: http://%s  or  http://%s.local\r\n", ip.toString().c_str(), cfg::HOSTNAME);
    printedAt_ = millis();
  }

  bool ap_ = false;
  int status_ = 0;
  char reason_[128] = "";
  IPAddress last_;
  uint32_t printedAt_ = 0;
};
