// PC test for src/web.cpp, src/wav.h and src/names.h: who may do what, and
// that a bad upload never costs the horn or the firmware. Run by tools/run_tests.sh.
#include <Arduino.h>
#include <LittleFS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include "battery.h"
#include "celebrate.h"
#include "config.h"
#include "names.h"
#include "nhl.h"
#include "settings.h"
#include "tower.h"
#include "wav.h"
#include "web.h"
#include "wifi_link.h"
ARDUINO_STUBS

FakeWiFi WiFi;
FakeFS LittleFS;
FakeUpdate Update;
WebServer *WebServer::instance;
Settings settings;
const char *const PATTERN_NAMES[PATTERN_COUNT] = {"a", "b", "c", "d", "e"};
static int saves, starts, forgets, teamChanges;
void settingsSave() { saves++; }
void settingsRename(const String &name) { settings.name = name; }
void celebrateStart(const String &) { starts++; }
void celebrateStop() {}
void celebrateStopAndWait() {}
bool celebrateActive() { return false; }
bool hornFilePresent() { return LittleFS.exists(HORN_PATH); }
String hornProblem() {
  File f = LittleFS.open(HORN_PATH, "r");
  Wav w;
  const char *why = readWavHeader(f, w);
  return why ? why : "";
}
void towerRun(uint32_t) {}
uint8_t towerLightCount() { return 6; }
void wifiForget() { forgets++; }
uint16_t batteryMillivolts() { return 0; }
uint8_t batteryPercent() { return 0; }
void nhlSetTeams(const String &) { teamChanges++; }
std::vector<GameView> nhlFavoriteGames() { return {{1, "STL", "COL", "LIVE", 1, 2}}; }
String nhlLastError() { return ""; }
uint32_t nhlLastPollMs() { return 0; }
uint32_t nhlLastPollTookMs() { return 0; }
uint32_t nhlPendingGoals() { return 0; }

static std::string le(uint32_t v, int n) {
  std::string s;
  while (n--) { s += (char)v; v >>= 8; }
  return s;
}
static std::string wav(size_t bytes, int format = 1, int bits = 16, const std::string &extra = "") {
  std::string f = "fmt " + le(16, 4) + le(format, 2) + le(1, 2) + le(22050, 4) + le(44100, 4) + le(2, 2) + le(bits, 2);
  return "RIFF" + le(36 + bytes, 4) + "WAVE" + f + extra + "data" + le(bytes, 4) + std::string(bytes, 'x');
}
static std::string firmware() {
  std::string b(5000, 0);
  b[0] = (char)0xE9;
  b[12] = 0x0D;
  b.replace(32, 4, le(0xABCD5432, 4));
  return b;
}
static std::string clean(const char *in) {
  char out[NAME_MAX_LEN + 1];
  cleanName(in, out, "goallight");
  return out;
}

int main() {
  settings.name = "goallight";
  settings.teams = "COL";
  webBegin();
  WebServer &w = *WebServer::instance;

  puts("names");
  check(clean("Beer Fridge!") == "beer-fridge", "\"Beer Fridge!\" becomes beer-fridge");
  check(clean("  --  ") == "goallight" && clean("") == "goallight", "nothing usable falls back to goallight");
  check(clean("<script>\"'&") == "script", "nothing that could break the page survives");
  check(clean("abcdefghijklmnopqrstuvw xyz").size() <= NAME_MAX_LEN, "long names are cut");

  puts("settings");
  WebServer::Fields form = {{"t", "COL"}, {"delay", "40"}, {"duration", "20"}, {"volume", "30"}, {"rpm", "250"}, {"poll", "5"}, {"bright", "80"}};
  w.request(HTTP_POST, "/save", form);
  check(settings.volume == 30 && settings.delayS == 40 && teamChanges == 0, "saving a volume leaves the goal tracking alone");
  check(settings.rpm == MAX_RPM, "the spin speed is capped");
  form[0].second = "BOS";
  w.request(HTTP_POST, "/save", form);
  check(settings.teams == "BOS" && teamChanges == 1, "changing the teams does not");
  check(w.request(HTTP_GET, "/") == 200 && w.body.find("</html>") != std::string::npos, "the main page comes out whole");

  check(w.request(HTTP_POST, "/name", {{"name", "Man Cave"}}) == 200 && settings.name == "man-cave" && ESP.restarts == 1, "renaming the light restarts it");
  ESP.restarts = 0;

  puts("other web sites");
  w.headers["Origin"] = "http://evil.example";
  check(w.request(HTTP_POST, "/test") == 403 && !starts, "a form from another site can't set the light off");
  settings.volume = 30; form[3].second = "100";
  check(w.request(HTTP_POST, "/save", form) == 403 && settings.volume == 30, "or change its settings");
  check(w.uploadFile("/upload", wav(4000)) == 400 && !hornFilePresent(), "or replace its horn");
  w.headers["Origin"] = "http://goallight.local";
  check(w.request(HTTP_POST, "/test") == 204 && starts == 1, "the light's own page can");
  w.headers["Origin"] = "";
  check(w.request(HTTP_POST, "/test") == 204 && starts == 2, "and so can a script that sends no origin");

  puts("password");
  check(w.request(HTTP_GET, "/update") == 403 && w.uploadFile("/update", firmware()) == 403 && !Update.done, "no firmware updates before a password is set");
  check(w.request(HTTP_POST, "/reset-wifi") == 403 && !forgets, "and no WiFi reset");
  check(w.request(HTTP_POST, "/password", {{"password", "short"}}) == 400 && settings.password.isEmpty(), "short passwords are refused");
  check(w.request(HTTP_POST, "/password", {{"password", "correct horse"}}) == 200 && settings.password == "correct horse", "the first one can be set");
  check(w.request(HTTP_POST, "/password", {{"password", "something else"}}) == 401 && settings.password == "correct horse", "changing it takes the old one");
  check(w.request(HTTP_GET, "/update") == 401 && w.uploadFile("/update", firmware()) == 401 && Update.slot.empty(), "an update without it is turned away unwritten");
  check(w.request(HTTP_POST, "/reset-wifi") == 401 && !forgets, "so is the WiFi reset");
  w.user = "admin"; w.password = "wrong password";
  check(w.uploadFile("/update", firmware()) == 401 && Update.slot.empty(), "and one with the wrong password");
  w.password = "correct horse";
  w.headers["Origin"] = "http://evil.example";
  check(w.uploadFile("/update", firmware()) == 400 && Update.slot.empty(), "another site can't ride on a browser that knows it");
  w.headers["Origin"] = "";
  check(w.uploadFile("/update", wav(4000)) == 400 && Update.slot.empty(), "a file that isn't firmware is refused");
  check(w.uploadFile("/update", firmware(), 3000) == 0 && !Update.done && ESP.restarts == 0, "an update that is cut off is not installed");
  check(w.uploadFile("/update", firmware()) == 200 && Update.slot == firmware() && ESP.restarts == 1, "a good update installs and restarts");
  check(w.request(HTTP_POST, "/reset-wifi") == 200 && forgets == 1, "the WiFi reset works with the password");

  puts("horn");
  std::string good = wav(200000);
  check(w.uploadFile("/upload", good) == 303 && *LittleFS.files[HORN_PATH] == good, "a good horn is stored whole");
  check(w.uploadFile("/upload", wav(1300000)) == 400 && w.body.find("room for") != std::string::npos && *LittleFS.files[HORN_PATH] == good,
        "one that is too big is refused, and the old one stays");
  check(w.uploadFile("/upload", std::string(5000, 'x')) == 400 && *LittleFS.files[HORN_PATH] == good, "so is a file that isn't a WAV");
  check(w.uploadFile("/upload", wav(500000)) == 303, "a big one fits in the old one's place");
  check(w.uploadFile("/upload", wav(4000, 1, 24)) == 400 && !hornFilePresent(), "24-bit sound is explained, not kept");
  check(w.uploadFile("/upload", good, 100000) == 0 && !hornFilePresent(), "half a horn is not kept");
  LittleFS.realLimit = 100000;
  check(w.uploadFile("/upload", good) == 400 && !hornFilePresent(), "nor one the disk could not take");
  LittleFS.realLimit = LittleFS.total;
  check(w.uploadFile("/upload", wav(4000, 1, 16, "LIST" + le(5, 4) + "abcde" + std::string(1, 0))) == 303, "extra parts in the file are skipped");
  check(w.uploadFile("/upload", wav(4000, 1, 16, "LIST" + le(0xFFFFFFF0, 4))) == 400, "a broken size in the file does no harm");
  check(w.uploadFile("/upload", "") == 400, "pressing Upload with no file says so");
  return finish();
}
