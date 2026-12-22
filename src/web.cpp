#include "web.h"
#include <LittleFS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include "battery.h"
#include "celebrate.h"
#include "config.h"
#include "names.h"
#include "nhl.h"
#include "settings.h"
#include "tower.h"
#include "wifi_link.h"

static WebServer server(80);

// The horn being uploaded. Empty hornError = fine so far.
static File hornFile;
static String hornError;
static bool hornStarted = false, hornStored = false;

// Firmware update over WiFi. Empty updateError = fine so far.
static String updateError;
static bool updateRunning = false;
static bool updateInstalled = false;
static const char FIRMWARE_BUILT[] = __DATE__ " " __TIME__;

static const char *TEAMS[] = {
    "ANA", "BOS", "BUF", "CGY", "CAR", "CHI", "COL", "CBJ", "DAL", "DET", "EDM",
    "FLA", "LAK", "MIN", "MTL", "NSH", "NJD", "NYI", "NYR", "OTT", "PHI", "PIT",
    "SJS", "SEA", "STL", "TBL", "TOR", "UTA", "VAN", "VGK", "WSH", "WPG"};

static const char PAGE_HEAD[] PROGMEM = R"HTML(<!doctype html><html><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Goal Light</title><style>
body{font-family:system-ui,sans-serif;max-width:640px;margin:0 auto;padding:16px;background:#111;color:#eee}
h1{color:#e33;margin:.2em 0}fieldset{border:1px solid #444;border-radius:8px;margin:12px 0}
.teams{display:grid;grid-template-columns:repeat(auto-fill,minmax(70px,1fr));gap:4px}
label{display:block;margin:6px 0}input[type=number]{width:80px}
input[type=text],input[type=password]{background:#222;color:#eee;border:1px solid #555;border-radius:6px;padding:8px;font-size:1em}
button,input[type=submit]{background:#c22;color:#fff;border:0;border-radius:6px;padding:10px 16px;font-size:1em;margin:4px 4px 4px 0}
.sec{background:#444}code,a{color:#fc6}#st{white-space:pre-wrap;font-family:monospace;font-size:.9em}
</style></head><body><h1>&#128680; Goal Light</h1>)HTML";

static const char PAGE_END[] PROGMEM = "</body></html>";

// --- Who may do what -----------------------------------------------------------
// Another web site open in someone's browser could post forms to this light.
// Browsers say which site a form came from; only take our own.
static bool fromOurPage() {
  String origin = server.header("Origin");
  if (!origin.length()) return true;   // not a browser form (curl, Home Assistant, ...)
  int at = origin.indexOf("://");
  return at > 0 && origin.substring(at + 3) == server.hostHeader();
}

static void sendMessage(int code, const String &html) {
  server.send(code, "text/html", String(FPSTR(PAGE_HEAD)) + "<p>" + html + "</p><p><a href=/>Back</a></p>" + FPSTR(PAGE_END));
}

static bool passwordGiven() {
  return settings.password.length() && server.authenticate(ADMIN_USER, settings.password.c_str());
}

// For what could take the light over: new firmware and the WiFi reset. Answers
// the request itself and returns false when the password is missing or wrong.
static bool passwordChecked() {
  if (!settings.password.length()) {
    sendMessage(403, "Set a password for this light first (at the bottom of its page).");
    return false;
  }
  if (passwordGiven()) return true;
  server.requestAuthentication(DIGEST_AUTH, "Goal light",
                               "The user name is " ADMIN_USER ", with this light's password. Forgotten? Hold TEST for 10 "
                               "seconds: that clears the password and the WiFi details.");
  return false;
}

// A POST that only our own pages may send.
static void onPost(const char *path, void (*handler)()) {
  server.on(path, HTTP_POST, [handler] {
    if (fromOurPage()) {
      handler();
    } else {
      sendMessage(403, "That request came from another web site.");
    }
  });
}

// --- Pages ------------------------------------------------------------------------
static void handleRoot() {
  String h;
  h.reserve(8000);
  h += FPSTR(PAGE_HEAD);
  h += "<p><a href=http://" + settings.name + ".local>" + settings.name + ".local</a></p>";
  h += F("<button onclick=\"fetch('/test',{method:'POST'})\">Test goal</button>"
         "<button class=sec onclick=\"fetch('/test-lights',{method:'POST'})\">Test lights only</button>"
         "<button class=sec onclick=\"fetch('/stop',{method:'POST'})\">Stop</button>"
         "<fieldset><legend>Status</legend><div id=st>loading…</div></fieldset>"
         "<form method=POST action=/save><fieldset><legend>Favorite teams</legend><div class=teams>");
  for (const char *t : TEAMS) {
    h += "<label><input type=checkbox name=t value=" + String(t);
    if (teamInList(settings.teams, t)) h += " checked";
    h += ">" + String(t) + "</label>";
  }
  h += F("</div></fieldset><fieldset><legend>Celebration</legend>");
  h += "<label>TV / stream delay <input type=number name=delay min=0 max=600 value=" +
       String(settings.delayS) + "> s</label>";
  h += "<label>Light duration <input type=number name=duration min=1 max=300 value=" +
       String(settings.durationS) + "> s</label>";
  h += "<label>Volume <input type=range name=volume min=0 max=100 value=" + String(settings.volume) +
       "></label>";
  h += F("<label>Light pattern <select name=pattern>");
  for (uint8_t i = 0; i < PATTERN_COUNT; i++) {
    h += "<option value=" + String(i) + (settings.pattern == i ? " selected>" : ">") +
         PATTERN_NAMES[i] + "</option>";
  }
  h += "</select></label>";
  h += "<label>Spin speed <input type=number name=rpm min=10 max=" + String(MAX_RPM) + " value=" +
       String(settings.rpm) + "> RPM (" + String(towerLightCount()) + " lights)</label>";
  h += "<label>Light brightness <input type=range name=bright min=10 max=100 value=" +
       String(settings.brightness) + "></label>";
  h += String("<label><input type=checkbox name=sound value=1") + (settings.sound ? " checked" : "") +
       "> Play horn</label>";
  h += "<label>Poll every <input type=number name=poll min=3 max=60 value=" +
       String(settings.livePollS) + "> s during games</label>";
  h += F("<input type=submit value=Save></fieldset></form>"
         "<form method=POST action=/upload enctype=multipart/form-data><fieldset><legend>Horn sound</legend>");
  h += hornFilePresent() ? F("Custom <code>horn.wav</code> installed. ")
                         : F("No WAV uploaded &mdash; using built-in synth siren. ");
  h += F("Upload a WAV made with <code>tools/make_horn.sh</code> (IMA ADPCM or 16-bit PCM, up to about 600 KB):<br>"
         "<input type=file name=f accept=.wav> <input type=submit value=Upload></fieldset></form>"
         "<form method=POST action=/delete-horn><button class=sec>Remove custom horn</button></form>"
         "<fieldset><legend>Firmware</legend>Installed build: ");
  h += FIRMWARE_BUILT;
  if (esp_ota_get_next_update_partition(nullptr)) {
    h += F("<br><a href=/update>Install an update</a> (asks for this light's password)");
  } else {
    h += F("<br>Updating over WiFi needs the full image flashed once over USB (see README).");
  }
  h += "</fieldset><form method=POST action=/name onsubmit=\"return confirm('Rename and restart the light?')\">"
       "<fieldset><legend>Name</legend>Every light on your network needs its own name.<br>"
       "http://<input type=text name=name size=14 maxlength=" + String(NAME_MAX_LEN) + " value=\"" + settings.name +
       "\">.local <input type=submit value=Rename></fieldset></form>";
  h += "<form method=POST action=/password><fieldset><legend>Password</legend>";
  h += settings.password.length() ? F("Firmware updates and the WiFi reset ask for it (user name <code>" ADMIN_USER "</code>).")
                                  : F("<b>Not set yet.</b> Firmware updates and the WiFi reset stay off until it is.");
  h += "<br><input type=password name=password autocomplete=new-password minlength=" + String(MIN_PASSWORD_LEN) +
       " maxlength=64 required> <input type=submit value=\"" + (settings.password.length() ? "Change" : "Set") +
       "\"></fieldset></form>";
  h += F("<form method=POST action=/reset-wifi onsubmit=\"return confirm('Forget WiFi and the password, and reboot into setup mode?')\">"
         "<button class=sec>Reset WiFi</button></form>"
         "<script>async function u(){try{let s=await (await fetch('/status')).json();"
         "let t=s.games.map(g=>`${g.away} ${g.as} @ ${g.home} ${g.hs}  [${g.state}]`).join('\\n')||'No games today for your teams';"
         "document.getElementById('st').textContent=t+`\\n\\nLast poll: ${s.ago}s ago ${s.err?'('+s.err+')':'OK'}, took ${(s.took/1000).toFixed(1)} s`"
         "+`\\nWiFi signal: ${s.rssi} dBm${s.rssi<-75?' (weak)':''}`"
         "+(s.mv?`\\nBattery: ${(s.mv/1000).toFixed(2)} V (${s.pct}%)${s.low?' LOW - plug in charger':''}`:'')+(s.pending?`\\nGoals queued (TV delay): ${s.pending}`:'')+(s.active?'\\n*** CELEBRATING ***':'');}catch(e){}}"
         "u();setInterval(u,3000)</script></body></html>");
  server.send(200, "text/html", h);
}

static void handleStatus() {
  String j = "{\"games\":[";
  bool first = true;
  for (auto &g : nhlFavoriteGames()) {
    if (!first) j += ',';
    first = false;
    j += "{\"away\":\"" + g.away + "\",\"home\":\"" + g.home + "\",\"as\":" + g.awayScore +
         ",\"hs\":" + g.homeScore + ",\"state\":\"" + g.state + "\"}";
  }
  j += "],\"ago\":" + String((millis() - nhlLastPollMs()) / 1000);
  j += ",\"took\":" + String(nhlLastPollTookMs()) + ",\"rssi\":" + String(WiFi.RSSI());
  j += ",\"err\":\"" + nhlLastError() + "\"";
  j += ",\"pending\":" + String(nhlPendingGoals());
  j += ",\"mv\":" + String(batteryMillivolts()) + ",\"pct\":" + String(batteryPercent());
  j += ",\"low\":" + String(batteryMillivolts() && batteryMillivolts() < VBAT_LOW_MV ? "true" : "false");
  j += ",\"active\":" + String(celebrateActive() ? "true" : "false") + "}";
  server.send(200, "application/json", j);
}

static void redirectHome() {
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleSave() {
  String teams;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) == "t") {
      if (teams.length()) teams += ',';
      teams += server.arg(i);
    }
  }
  settings.delayS = constrain(server.arg("delay").toInt(), 0, 600);
  settings.durationS = constrain(server.arg("duration").toInt(), 1, 300);
  settings.volume = constrain(server.arg("volume").toInt(), 0, 100);
  settings.livePollS = constrain(server.arg("poll").toInt(), 3, 60);
  settings.sound = server.hasArg("sound");
  settings.pattern = constrain(server.arg("pattern").toInt(), 0, PATTERN_COUNT - 1);
  settings.rpm = constrain(server.arg("rpm").toInt(), 10, MAX_RPM);
  settings.brightness = constrain(server.arg("bright").toInt(), 10, 100);
  // Only new teams touch the goal tracking: saving a volume in the middle of
  // a game must not lose a goal.
  if (teams != settings.teams) {
    settings.teams = teams;
    nhlSetTeams(teams);
  }
  settingsSave();
  redirectHome();
}

static void restartSoon() {
  delay(1000);  // let the page go out
  ESP.restart();
}

static void handleName() {
  char name[NAME_MAX_LEN + 1];
  cleanName(server.arg("name").c_str(), name, HOSTNAME);
  settingsRename(name);
  sendMessage(200, String("Renamed. The light is restarting; in about 20 seconds, open <a href=http://") + name + ".local>http://" +
                       name + ".local</a>.");
  restartSoon();
}

static void handlePassword() {
  // The first password is free to set; after that, changing it takes the old one.
  if (settings.password.length() && !passwordChecked()) return;
  String password = server.arg("password");
  if (password.length() < MIN_PASSWORD_LEN || password.length() > 64) {
    sendMessage(400, "The password needs " + String(MIN_PASSWORD_LEN) + " to 64 characters.");
    return;
  }
  settings.password = password;
  settingsSave();
  sendMessage(200, "Password saved. The user name that goes with it is <code>" ADMIN_USER "</code>.");
}

static void handleResetWifi() {
  if (!passwordChecked()) return;
  sendMessage(200, "WiFi cleared, rebooting into setup mode...");
  delay(500);
  wifiForget();
}

// --- Horn upload --------------------------------------------------------------------
// Room for a new horn, counting what the old one gives back.
static size_t hornRoom() {
  size_t room = LittleFS.totalBytes() - LittleFS.usedBytes();
  File old = LittleFS.open(HORN_PATH, "r");
  if (old) room += old.size();
  const size_t spare = 12 * 1024;   // for the file system's own use
  return room > spare ? room - spare : 0;
}

static String kb(size_t bytes) { return String((unsigned)(bytes / 1024)) + " KB"; }

static void dropHorn(const String &why) {
  hornError = why;
  if (hornFile) hornFile.close();
  LittleFS.remove(HORN_PATH);
}

// Checks what it can before it touches the horn that is already there: there is
// not room for two, so the old one goes when the new one starts to arrive.
static void handleHornData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    hornError = "";
    hornStarted = hornStored = false;
    size_t size = server.clientContentLength(), room = hornRoom();
    if (!fromOurPage()) {
      hornError = "that upload came from another web site.";
    } else if (size > room) {
      hornError = "the file is " + kb(size) + " and the light has room for " + kb(room) +
                  ". Make it shorter, or let <code>tools/make_horn.sh</code> compress it.";
    }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (hornError.length() || !up.currentSize) return;
    if (!hornStarted) {
      if (up.currentSize < 12 || memcmp(up.buf, "RIFF", 4) || memcmp(up.buf + 8, "WAVE", 4)) {
        hornError = "it is not a WAV file.";
        return;
      }
      celebrateStopAndWait();
      LittleFS.remove(HORN_PATH);
      hornFile = LittleFS.open(HORN_PATH, "w");
      hornStarted = true;
    }
    if (!hornFile || hornFile.write(up.buf, up.currentSize) != up.currentSize) {
      dropHorn("the light ran out of room for it.");
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (hornError.length() || !hornStarted) return;
    hornFile.close();
    String problem = hornProblem();
    if (problem.length()) {
      dropHorn(problem + ".");
    } else {
      hornStored = true;
      Serial.printf("[web] horn uploaded, %u bytes\n", (unsigned)up.totalSize);
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (hornStarted && !hornStored) dropHorn("the upload was interrupted.");
  }
}

static void handleHornDone() {
  if (hornStored) {
    hornStored = false;
    redirectHome();
    return;
  }
  String h = "The horn was not installed: " + (hornError.length() ? hornError : String("no file was received."));
  h += hornFilePresent() ? "</p><p>The light still has the horn it had." : "</p><p>The light uses its built-in siren until you upload one.";
  hornError = "";
  sendMessage(400, h);
}

// --- Firmware update ------------------------------------------------------------------
static void handleUpdatePage() {
  if (!passwordChecked()) return;
  String h = FPSTR(PAGE_HEAD);
  h += "<form method=POST action=/update enctype=multipart/form-data "
       "onsubmit=\"this.querySelector('[type=submit]').value='Installing, about a minute...'\">"
       "<fieldset><legend>Firmware</legend>Installed build: ";
  h += FIRMWARE_BUILT;
  h += "<br>Choose the <code>-update.bin</code> file. Keep the light switched on until it restarts.<br>"
       "<input type=file name=f accept=.bin> <input type=submit value=\"Install update\"></fieldset></form>"
       "<p><a href=/>Back</a></p>";
  h += FPSTR(PAGE_END);
  server.send(200, "text/html", h);
}

// True when these first bytes of an upload start an application image for
// this chip. Turns away the horn, the full USB image (it starts with the
// bootloader) and firmware for other boards before anything is written.
static bool looksLikeFirmware(const uint8_t *b, size_t n) {
  if (n < 36 || b[0] != ESP_IMAGE_HEADER_MAGIC) return false;
  uint16_t chip = b[12] | (b[13] << 8);
  uint32_t magic = b[32] | (b[33] << 8) | (b[34] << 16) | ((uint32_t)b[35] << 24);
  return chip == CONFIG_IDF_FIRMWARE_CHIP_ID && magic == ESP_APP_DESC_MAGIC_WORD;
}

// Writes the upload into the firmware slot that is not running. The running
// firmware is untouched until the whole image has arrived and checked out.
static void handleUpdateData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateError = "";
    updateRunning = updateInstalled = false;
    if (!fromOurPage()) {
      updateError = "that upload came from another web site.";
      return;
    }
    if (!passwordGiven()) {
      updateError = "it needs this light's password.";   // handleUpdateDone() asks for it
      return;
    }
    celebrateStop();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (updateError.length()) return;
    if (!updateRunning) {
      if (!looksLikeFirmware(up.buf, up.currentSize)) {
        updateError = "that is not a firmware update for this light. Use the file whose name ends in -update.bin.";
        return;
      }
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        updateError = Update.errorString();
        return;
      }
      updateRunning = true;
      Serial.println("[update] receiving firmware");
    }
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      updateError = Update.errorString();
      Update.abort();
      updateRunning = false;
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (updateError.length()) return;
    if (!updateRunning) {
      updateError = "no file was received.";
    } else if (!Update.end(true)) {
      updateError = Update.errorString();
    } else {
      updateInstalled = true;
    }
    updateRunning = false;
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (updateRunning) Update.abort();
    updateRunning = false;
    updateError = "the upload was interrupted.";
  }
}

static void handleUpdateDone() {
  bool ok = updateInstalled;
  updateInstalled = false;
  if (!ok) {
    if (!passwordChecked()) return;
    if (!updateError.length()) updateError = "no file was received.";
    Serial.printf("[update] %s\n", updateError.c_str());
    sendMessage(400, "Update failed: " + updateError + "</p><p>The light is still running the firmware it had.");
    return;
  }
  Serial.println("[update] installed, restarting");
  server.send(200, "text/html", String(FPSTR(PAGE_HEAD)) +
              "<meta http-equiv=refresh content=\"25;url=/\"><p>Update installed. The light is restarting; "
              "this page reloads in 25 seconds.</p>" + FPSTR(PAGE_END));
  restartSoon();
}

void webBegin() {
  static const char *headers[] = {"Origin"};
  server.collectHeaders(headers, 1);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/update", HTTP_GET, handleUpdatePage);
  onPost("/save", handleSave);
  onPost("/name", handleName);
  onPost("/password", handlePassword);
  onPost("/reset-wifi", handleResetWifi);
  onPost("/test", [] {
    celebrateStart("test from web");
    server.send(204);
  });
  onPost("/test-lights", [] {
    towerRun(10000);
    server.send(204);
  });
  onPost("/stop", [] {
    celebrateStop();
    server.send(204);
  });
  onPost("/delete-horn", [] {
    celebrateStopAndWait();
    LittleFS.remove(HORN_PATH);
    redirectHome();
  });
  server.on("/upload", HTTP_POST, handleHornDone, handleHornData);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateData);
  server.begin();
}

void webLoop() { server.handleClient(); }
