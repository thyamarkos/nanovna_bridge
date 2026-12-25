#pragma once
#include <Arduino.h>

#define DEBUG_SERIAL 1

namespace cfg {
  constexpr char WIFI_SSID[] = "your-ssid";
  constexpr char WIFI_PASS[] = "your-password";
  constexpr char AP_SSID[]   = "NanoVNA-Bridge";   // fallback if STA fails
  constexpr char AP_PASS[]   = "change-me";       // min. 8 chars
  constexpr char HOSTNAME[]  = "nanovna";          // http://nanovna.local

  constexpr int      RX_PIN = D7;                  // <- H4 UART_TX
  constexpr int      TX_PIN = D6;                  // -> H4 UART_RX
  constexpr uint32_t BAUD   = 115200;              // default; change it on the status page

  // H4 rated range. The DiSlord firmware accepts more, but accuracy drops.
  constexpr uint32_t FREQ_MIN = 10000UL;           // 10 kHz
  constexpr uint32_t FREQ_MAX = 1500000000UL;      // 1.5 GHz

  constexpr size_t   LOG_SIZE = 16384;             // UART terminal buffer
  constexpr uint16_t MAX_POINTS = 201;
  constexpr uint32_t TIMEOUT_MS = 8000;
  constexpr uint32_t WIFI_WAIT_MS = 15000;
}
