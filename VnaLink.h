#pragma once
#include "config.h"
#include "UartLog.h"
#include "DeviceInfo.h"

// Non-blocking driver for the NanoVNA serial shell: repeats "scan" forever,
// slipping at most one status query between two sweeps.
class VnaLink {
public:
  VnaLink(HardwareSerial& port, UartLog& uart) : port_(port), uart_(uart) {}

  void begin(uint32_t baud) {
    baud_ = baud;
    port_.setRxBufferSize(8192);
    port_.begin(baud_, SERIAL_8N1, cfg::RX_PIN, cfg::TX_PIN);
    send("");
  }

  // Drops the command in progress and starts over at the new speed.
  bool setBaud(uint32_t baud) {
    if (baud < 9600 || baud > 3000000) return false;
    baud_ = baud;
    port_.updateBaudRate(baud_);
    note(("UART speed " + String(baud_)).c_str());
    busy_ = false;
    device_.refresh();
    send("");
    return true;
  }

  void poll() {
    if (!busy_) next();
    while (busy_ && port_.available()) consume(receive());
    if (busy_ && millis() - progressAt_ > cfg::TIMEOUT_MS) onTimeout();
  }

  // Takes effect from the next sweep.
  bool configure(uint32_t start, uint32_t stop, uint16_t points) {
    if (start < cfg::FREQ_MIN || stop > cfg::FREQ_MAX || start >= stop) return false;
    if (points < 11 || points > cfg::MAX_POINTS) return false;
    start_ = start;
    stop_ = stop;
    points_ = points;
    return true;
  }

  const String& json() const { return json_; }
  DeviceInfo& device() { return device_; }
  uint32_t sweeps() const { return seq_; }
  uint32_t timeouts() const { return timeouts_; }
  uint32_t start() const { return start_; }
  uint32_t stop() const { return stop_; }
  uint16_t points() const { return points_; }
  uint32_t baud() const { return baud_; }

private:
  char receive() {
    char c = port_.read();
    uart_.add(c);
    return c;
  }

  void send(const char* command) {
    uart_.mark(">> ", command);
    port_.print(command);
    port_.print("\r");
  }

  void next() {
    while (port_.available()) receive();
    count_ = len_ = 0;
    query_ = query_ ? nullptr : device_.due();     // never two queries in a row
    if (query_) requestQuery();
    else requestSweep();
    progressAt_ = millis();
    busy_ = true;
  }

  void requestQuery() {
    query_->askedAt = millis();
    query_->force = false;
    echoed_ = false;
    answer_ = "";
    send(query_->cmd);
  }

  void requestSweep() {
    reqStart_ = start_;
    reqStop_ = stop_;
    reqPoints_ = points_;
    char cmd[48];
    snprintf(cmd, sizeof(cmd), "scan %lu %lu %u 3", (unsigned long)reqStart_,
             (unsigned long)reqStop_, reqPoints_);
    send(cmd);
  }

  void consume(char c) {
    if (c == '\n') return endLine();
    if (c != '\r' && len_ < sizeof(line_) - 1) line_[len_++] = c;
    if (isPrompt()) finish();
  }

  // A prompt before the echo (query) or before data (sweep) is a leftover.
  bool isPrompt() const {
    bool answered = query_ ? echoed_ : count_ > 0;
    return answered && len_ == 4 && memcmp(line_, "ch> ", 4) == 0;
  }

  void endLine() {
    line_[len_] = '\0';
    if (query_) collect();
    else parsePoint();
    len_ = 0;
  }

  // The shell echoes the command first; the reply follows.
  void collect() {
    if (!echoed_) {
      size_t n = strlen(query_->cmd);
      echoed_ = len_ >= n && strcmp(line_ + len_ - n, query_->cmd) == 0;
      if (echoed_) progressAt_ = millis();
    } else if (answer_.length() < 1024) {
      if (answer_.length()) answer_ += '\n';
      answer_ += line_;
    }
  }

  // Data line: "<freq> <re> <im>". Echo and noise fail to parse.
  // The decimal mark follows the H4's SEPARATOR setting. DipStick has no menu for it and can
  // inherit "comma" from the stock firmware's saved flags, so accept both.
  void parsePoint() {
    unsigned long freq;
    float re, im;
    if (count_ >= reqPoints_) return;
    for (size_t i = 0; i < len_; i++)
      if (line_[i] == ',') line_[i] = '.';
    if (sscanf(line_, "%lu %f %f", &freq, &re, &im) != 3) return;
    re_[count_] = re;
    im_[count_] = im;
    count_++;
    progressAt_ = millis();
  }

  void finish() {
    busy_ = false;
    len_ = 0;
    if (query_) store();
    else if (count_ == reqPoints_) publish();
    else note("incomplete sweep");
  }

  void store() {
    query_->reply = answer_;
    query_->answeredAt = millis();
  }

  void onTimeout() {
    timeouts_++;
    busy_ = false;
    send("");
    note("timeout: check wiring, UART speed and that the NanoVNA is set to its serial port");
  }

  void publish() {
    json_ = "{\"seq\":" + String(++seq_) + ",\"start\":" + String(reqStart_) +
            ",\"stop\":" + String(reqStop_) + ",\"s11\":[";
    for (uint16_t i = 0; i < count_; i++) appendPoint(i);
    json_ += "]}";
  }

  void appendPoint(uint16_t i) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%s[%.5f,%.5f]", i ? "," : "", re_[i], im_[i]);
    json_ += buf;
  }

  void note(const char* msg) {
    uart_.mark("## ", msg);
#if DEBUG_SERIAL
    Serial.println(msg);
#endif
  }

  HardwareSerial& port_;
  UartLog& uart_;
  DeviceInfo device_;
  Query* query_ = nullptr;
  String answer_;
  bool echoed_ = false;
  uint32_t timeouts_ = 0;
  uint32_t baud_ = cfg::BAUD;
  uint32_t start_ = 6900000, stop_ = 7300000;      // 40 m
  uint16_t points_ = 101;
  uint32_t reqStart_ = 0, reqStop_ = 0, seq_ = 0;
  uint32_t progressAt_ = 0;                        // last understood reply; noise must not count
  uint16_t reqPoints_ = 0, count_ = 0;
  float re_[cfg::MAX_POINTS], im_[cfg::MAX_POINTS];
  char line_[128];
  size_t len_ = 0;
  bool busy_ = false;
  String json_ = "{\"seq\":0}";
};
