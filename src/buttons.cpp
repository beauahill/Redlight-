#include "buttons.h"
#include <Arduino.h>
#include "celebrate.h"
#include "config.h"
#include "settings.h"
#include "tower.h"
#include "wifi_link.h"

enum Button { BTN_NONE, BTN_TEST, BTN_VOL_UP, BTN_VOL_DOWN };

static Button readRaw() {
#ifdef PIN_BUTTONS_ADC
  uint32_t mv = analogReadMilliVolts(PIN_BUTTONS_ADC);
  if (mv < BTN_TEST_MAX_MV) return BTN_TEST;
  if (mv < BTN_VOLUP_MAX_MV) return BTN_VOL_UP;
  if (mv < BTN_VOLDN_MAX_MV) return BTN_VOL_DOWN;
  return BTN_NONE;
#else
  return digitalRead(PIN_BUTTON) == LOW ? BTN_TEST : BTN_NONE;
#endif
}

static void changeVolume(int delta) {
  settings.volume = constrain((int)settings.volume + delta, 0, 100);
  settingsSave();
  Serial.printf("[btn] volume %u\n", settings.volume);
  celebrateBeep();
}

void buttonsBegin() {
#ifndef PIN_BUTTONS_ADC
  pinMode(PIN_BUTTON, INPUT_PULLUP);
#endif
}

void buttonsLoop() {
  static Button stable = BTN_NONE, last = BTN_NONE;
  static uint32_t changedAt = 0, lastLoop = 0, heldMs = 0;

  uint32_t t = millis();
  uint32_t gap = t - lastLoop;
  lastLoop = t;

  Button now = readRaw();
  if (now != last) {
    last = now;
    changedAt = t;
    return;
  }

  if (now == stable) {
    // Only count time the button was actually seen held. If something kept this
    // loop away for a while, the button may have been let go in between, and
    // forgetting the WiFi details must never come from a tap.
    if (stable == BTN_TEST && heldMs < WIFI_HOLD_MS) {
      heldMs += gap < 50 ? gap : 50;
      if (heldMs >= WIFI_HOLD_MS) {
        celebrateStop();
        towerFlash(3);
        wifiForget();
      }
    }
    return;
  }
  if (t - changedAt < 30) return;  // debounce

  Button released = stable;
  bool wasTap = heldMs < WIFI_HOLD_MS;
  stable = now;
  heldMs = 0;
  if (stable == BTN_VOL_UP) changeVolume(VOLUME_STEP);
  if (stable == BTN_VOL_DOWN) changeVolume(-VOLUME_STEP);
  if (stable == BTN_NONE && released == BTN_TEST && wasTap) {
    if (celebrateActive()) {
      celebrateStop();
    } else {
      celebrateStart("button test");
    }
  }
}
