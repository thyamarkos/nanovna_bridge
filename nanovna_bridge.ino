// NanoVNA-H4 WiFi bridge for Seeed XIAO ESP32-C6 (arduino-esp32 3.x)
#include "config.h"
#include "Net.h"
#include "VnaLink.h"
#include "WebUi.h"

Net net;
UartLog uartLog;
VnaLink vna(Serial1, uartLog);
WebUi ui(vna, uartLog);

void setup() {
  Serial.begin(115200);
  net.begin();
  vna.begin();
  ui.begin();
}

void loop() {
  ui.poll();
  vna.poll();
  net.poll();
}
