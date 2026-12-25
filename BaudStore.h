#pragma once
#include <Preferences.h>
#include "config.h"

// UART speed chosen in the browser, kept in flash. cfg::BAUD until one is chosen.
class BaudStore {
public:
  static uint32_t load() {
    Preferences prefs;
    prefs.begin("bridge", true);
    uint32_t baud = prefs.getUInt("baud", cfg::BAUD);
    prefs.end();
    return baud;
  }

  static void save(uint32_t baud) {
    Preferences prefs;
    prefs.begin("bridge", false);
    prefs.putUInt("baud", baud);
    prefs.end();
  }
};
