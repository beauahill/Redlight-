// PC test for src/buttons.cpp. Run by tools/run_tests.sh.
#include <Arduino.h>
#include "buttons.h"
#include "celebrate.h"
#include "config.h"
#include "settings.h"
#include "tower.h"
#include "wifi_link.h"
ARDUINO_STUBS

Settings settings;
static int starts, stops, forgets, beeps;
static bool active;
void settingsSave() {}
void celebrateBeep() { beeps++; }
bool celebrateActive() { return active; }
void celebrateStart(const String &) { starts++; active = true; }
void celebrateStop() { stops++; active = false; }
void towerFlash(uint8_t) {}
void wifiForget() { forgets++; }

// Presses the button that reads `mv` for `holdMs`, starting at 1 s. At
// `stallAt` the loop is kept away for `stallMs`, as by a big upload.
static void press(uint32_t mv, uint32_t holdMs, uint32_t stallAt = 0, uint32_t stallMs = 0) {
  starts = stops = forgets = beeps = 0;
  active = false;
  uint32_t t0 = fakeNow;
  bool stalled = !stallMs;
  while (fakeNow - t0 < holdMs + stallMs + 3000) {
    uint32_t t = fakeNow - t0;
    fakeButtonMv = t >= 1000 && t < 1000 + holdMs ? mv : 3300;
    buttonsLoop();
    if (!stalled && t >= stallAt) {
      fakeNow += stallMs;
      stalled = true;
    }
    fakeNow += 5;
  }
}

int main() {
  buttonsBegin();
  settings.volume = 50;
  press(0, 100);
  check(starts == 1 && !forgets, "a tap on TEST starts one celebration");
  press(0, 300, 1100, 12000);
  check(starts == 1 && !forgets, "a tap during a 12 s stall does not erase the WiFi details");
  press(0, 300, 1100, 60000);
  check(!forgets, "nor during a 60 s stall");
  press(0, 9000);
  check(!forgets, "holding TEST for 9 s does not either");
  press(0, 10500);
  check(forgets == 1 && !starts, "holding TEST for 10 s does, once, while it is still held");
  press(600, 100);
  check(settings.volume == 60 && beeps == 1, "VOL+ raises the volume and beeps");
  press(1300, 100);
  check(settings.volume == 50 && beeps == 1, "VOL- lowers it");
  press(0, 15);
  check(!starts, "a 15 ms glitch is ignored");
  return finish();
}
