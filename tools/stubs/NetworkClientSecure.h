#pragma once
#include "Arduino.h"
// Answers each request at once with whatever the test's serve() returns.
std::string serve(const std::string &path);
struct NetworkClientSecure {
  std::string out;
  size_t pos = 0;
  bool up = false;
  void setInsecure() {}
  void setHandshakeTimeout(int) {}
  bool connected() { return up; }
  void stop() { up = false; out.clear(); pos = 0; }
  bool connect(const char *, int, int) { return up = true; }
  size_t write(const uint8_t *b, size_t n) {
    std::string r((const char *)b, n);
    size_t a = r.find(' ') + 1;
    out = serve(r.substr(a, r.find(' ', a) - a));
    pos = 0;
    delay(200);
    return n;
  }
  int available() { return (int)(out.size() - pos); }
  int read(uint8_t *b, size_t n) {
    n = std::min(n, out.size() - pos);
    memcpy(b, out.data() + pos, n);
    pos += n;
    return (int)n;
  }
};
