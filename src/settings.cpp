#include "settings.h"
#include <Preferences.h>
#include <mutex>
#include "config.h"
#include "names.h"

Settings settings;
static Preferences prefs;
// The WiFi setup page runs in its own task and can save while a volume button does.
static std::mutex saving;

void settingsLoad() {
  prefs.begin("goallight", true);
  char name[NAME_MAX_LEN + 1];
  cleanName(prefs.getString("name", HOSTNAME).c_str(), name, HOSTNAME);
  settings.name = name;
  settings.password = prefs.getString("password", "");
  settings.teams = prefs.getString("teams", DEFAULT_TEAMS);
  settings.delayS = prefs.getUShort("delay", DEFAULT_DELAY_S);
  settings.durationS = prefs.getUShort("duration", DEFAULT_DURATION_S);
  settings.volume = prefs.getUChar("volume", DEFAULT_VOLUME);
  settings.livePollS = prefs.getUChar("poll", DEFAULT_LIVE_POLL_S);
  settings.sound = prefs.getBool("sound", true);
  settings.pattern = prefs.getUChar("pattern", DEFAULT_PATTERN);
  settings.rpm = constrain((int)prefs.getUChar("rpm", DEFAULT_RPM), 10, MAX_RPM);
  settings.brightness = prefs.getUChar("bright", DEFAULT_BRIGHTNESS);
  prefs.end();
}

static void save() {
  prefs.begin("goallight", false);
  prefs.putString("name", settings.name);
  prefs.putString("password", settings.password);
  prefs.putString("teams", settings.teams);
  prefs.putUShort("delay", settings.delayS);
  prefs.putUShort("duration", settings.durationS);
  prefs.putUChar("volume", settings.volume);
  prefs.putUChar("poll", settings.livePollS);
  prefs.putBool("sound", settings.sound);
  prefs.putUChar("pattern", settings.pattern);
  prefs.putUChar("rpm", settings.rpm);
  prefs.putUChar("bright", settings.brightness);
  prefs.end();
}

void settingsSave() {
  std::lock_guard<std::mutex> l(saving);
  save();
}

void settingsRename(const String &name) {
  std::lock_guard<std::mutex> l(saving);
  settings.name = name;
  save();
}
