#pragma once
#include "config.h"

// Ring buffer holding the UART traffic for the browser terminal.
class UartLog {
public:
  void add(char c) {
    if (c == '\r') return;
    bool printable = c == '\n' || (c >= 32 && c < 127);
    buf_[head_++ % cfg::LOG_SIZE] = printable ? c : '.';
  }

  // Starts a new line: ">> " = sent to the VNA, "## " = bridge message.
  void mark(const char* prefix, const char* text) {
    if (head_ && buf_[(head_ - 1) % cfg::LOG_SIZE] != '\n') add('\n');
    while (*prefix) add(*prefix++);
    while (*text) add(*text++);
    add('\n');
  }

  // Returns the bytes after pos and moves pos to the end.
  String readFrom(uint32_t& pos) const {
    if (pos > head_) pos = 0;                      // bridge rebooted
    String out;
    if (head_ - pos > cfg::LOG_SIZE) {
      pos = head_ - cfg::LOG_SIZE;
      out = "\n## ...older data dropped...\n";
    }
    out.reserve(out.length() + head_ - pos);
    while (pos < head_) out += buf_[pos++ % cfg::LOG_SIZE];
    return out;
  }

private:
  char buf_[cfg::LOG_SIZE];
  uint32_t head_ = 0;
};
