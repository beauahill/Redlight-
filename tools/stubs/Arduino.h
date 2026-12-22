#pragma once
// Just enough of the Arduino world to run the firmware's own source files on a
// PC (see tools/run_tests.sh). Time only moves when a test moves it.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <vector>

extern std::atomic<uint32_t> fakeNow;
inline uint32_t millis() { return fakeNow; }
inline void delay(uint32_t ms) { fakeNow += ms; }

#define HEX 16
#define PROGMEM
#define F(s) (s)
#define FPSTR(s) (s)
#define constrain(v, lo, hi) std::min(std::max((int)(v), (int)(lo)), (int)(hi))

class String {
 public:
  std::string s;
  String(const char *c = "") : s(c ? c : "") {}
  String(const std::string &x) : s(x) {}
  explicit String(char c) : s(1, c) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned v) : s(std::to_string(v)) {}
  String(unsigned long v) : s(std::to_string(v)) {}
  String(uint32_t v, int) { char b[16]; snprintf(b, sizeof(b), "%x", (unsigned)v); s = b; }
  const char *c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
  bool isEmpty() const { return s.empty(); }
  void reserve(size_t n) { s.reserve(n); }
  long toInt() const { return atol(s.c_str()); }
  bool startsWith(const String &p) const { return s.rfind(p.s, 0) == 0; }
  String substring(size_t a) const { return s.substr(std::min(a, s.size())); }
  String substring(size_t a, size_t b) const { return s.substr(std::min(a, s.size()), b - a); }
  int indexOf(const String &x) const { size_t i = s.find(x.s); return i == std::string::npos ? -1 : (int)i; }
  int indexOf(char c) const { size_t i = s.find(c); return i == std::string::npos ? -1 : (int)i; }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator==(const char *o) const { return s == o; }
  bool operator!=(const String &o) const { return s != o.s; }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { s += o; return *this; }
  String &operator+=(char c) { s += c; return *this; }
};
inline String operator+(const String &a, const String &b) { return a.s + b.s; }
inline String operator+(const String &a, const char *b) { return a.s + b; }
inline String operator+(const String &a, int b) { return a.s + std::to_string(b); }
inline String operator+(const char *a, const String &b) { return a + b.s; }

struct FakeSerial {
  bool quiet = true;
  template <class... A> void printf(const char *f, A... a) { if (!quiet) ::printf(f, a...); }
  void println(const char *t) { if (!quiet) puts(t); }
};
extern FakeSerial Serial;

struct FakeEsp { int restarts = 0; void restart() { restarts++; } };
extern FakeEsp ESP;

extern uint32_t fakeButtonMv;
inline uint32_t analogReadMilliVolts(int) { return fakeButtonMv; }

// Light outputs: the last level written to each pin.
#define OUTPUT 1
#define HIGH 1
#define LOW 0
extern int fakeDuty[64];
inline void pinMode(int, int) {}
inline bool ledcAttach(int, int, int) { return true; }
inline void ledcWrite(int pin, uint32_t duty) { fakeDuty[pin] = (int)duty; }
inline void digitalWrite(int pin, int v) { fakeDuty[pin] = v ? 255 : 0; }

// FreeRTOS: tests call the tasks' work themselves.
typedef void *TaskHandle_t;
#define pdMS_TO_TICKS(ms) (ms)
#define pdTRUE 1
#define portMAX_DELAY 0xFFFFFFFF
inline uint32_t ulTaskNotifyTake(int, uint32_t) { return 1; }
inline void xTaskNotifyGive(TaskHandle_t) {}
inline void vTaskDelay(uint32_t ms) { delay(ms); }
inline int xTaskCreate(void (*)(void *), const char *, int, void *, int, TaskHandle_t *) { return 1; }

// What every test needs exactly once.
#define ARDUINO_STUBS \
  std::atomic<uint32_t> fakeNow{1000}; \
  FakeSerial Serial; \
  FakeEsp ESP; \
  uint32_t fakeButtonMv = 3300; \
  int fakeDuty[64]; \
  static int failures = 0; \
  static void check(bool ok, const char *what) { \
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what); \
    if (!ok) failures++; \
  } \
  static int finish() { \
    printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures); \
    return failures ? 1 : 0; \
  }
