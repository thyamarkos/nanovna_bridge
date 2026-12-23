#pragma once
#include "config.h"

// A read-only shell command that is repeated every "every" ms.
struct Query {
  const char* cmd;
  uint32_t every;
  String reply;
  uint32_t askedAt = 0, answeredAt = 0;
  bool force = true;

  bool due() const { return force || millis() - askedAt >= every; }
};

// What we know about the NanoVNA itself.
class DeviceInfo {
public:
  Query* due() {
    for (Query& q : queries_)
      if (q.due()) return &q;
    return nullptr;
  }

  void refresh() {
    for (Query& q : queries_) q.force = true;
  }

  // JSON members: "vbat":"...","age_vbat":3, ... (age -1 = never answered)
  String json() const {
    String out;
    for (const Query& q : queries_) {
      long age = q.answeredAt ? (long)((millis() - q.answeredAt) / 1000) : -1;
      out += String("\"") + q.cmd + "\":" + quote(q.reply) + ",\"age_" + q.cmd +
             "\":" + String(age) + ",";
    }
    return out;
  }

  static String quote(const String& text) {
    String out = "\"";
    for (unsigned i = 0; i < text.length(); i++) {
      char c = text[i];
      if (c == '\n') out += "\\n";
      else if (c == '"' || c == '\\') { out += '\\'; out += c; }
      else if (c >= 32 && c < 127) out += c;
    }
    out += '"';
    return out;
  }

private:
  Query queries_[5] = {{"vbat", 10000}, {"version", 60000}, {"info", 60000},
                       {"cal", 15000}, {"bandwidth", 30000}};
};
