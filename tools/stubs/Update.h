#pragma once
#include "Arduino.h"
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
struct FakeUpdate {
  std::string slot;
  bool running = false, done = false;
  bool begin(size_t) { slot.clear(); done = false; return running = true; }
  size_t write(uint8_t *b, size_t n) { slot.append((char *)b, n); return n; }
  bool end(bool) { running = false; return done = true; }
  void abort() { running = false; slot.clear(); }
  const char *errorString() { return "error"; }
};
extern FakeUpdate Update;
