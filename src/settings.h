#pragma once
#include <Arduino.h>

struct Settings {
  String name;           // network name: http://<name>.local
  String password;       // needed to update the firmware or reset WiFi; "" = not set yet
  String teams;          // "COL,BOS"
  uint16_t delayS;
  uint16_t durationS;
  uint8_t volume;        // 0-100
  uint8_t livePollS;
  bool sound;            // false = light only
  uint8_t pattern;       // LightPattern
  uint8_t rpm;           // spin speed
  uint8_t brightness;    // max light level, 10-100 %
};

extern Settings settings;

// True when `abbrev` is a whole entry of a comma-separated list like "COL,BOS".
static inline bool teamInList(const String &teams, const String &abbrev) {
  if (abbrev.isEmpty()) return false;
  String padded = "," + teams + ",";
  return padded.indexOf("," + abbrev + ",") >= 0;
}

void settingsLoad();
void settingsSave();
void settingsRename(const String &name);   // sets the name and saves
