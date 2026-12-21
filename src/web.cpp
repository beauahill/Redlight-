#include "web.h"
#include <LittleFS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_ota_ops.h>
#include "battery.h"
#include "celebrate.h"
#include "config.h"
#include "nhl.h"
#include "settings.h"
#include "tower.h"

static WebServer server(80);
static File uploadFile;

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
button,input[type=submit]{background:#c22;color:#fff;border:0;border-radius:6px;padding:10px 16px;font-size:1em;margin:4px 4px 4px 0}
.sec{background:#444}code{color:#fc6}#st{white-space:pre-wrap;font-family:monospace;font-size:.9em}
</style></head><body><h1>&#128680; Goal Light</h1>)HTML";

static void handleRoot() {
  String h;
  h.reserve(6000);
  h += FPSTR(PAGE_HEAD);
  h += F("<button onclick=\"fetch('/test',{method:'POST'})\">Test goal</button>"
         "<button class=sec onclick=\"fetch('/test-lights',{method:'POST'})\">Test lights only</button>"
         "<button class=sec onclick=\"fetch('/stop',{method:'POST'})\">Stop</button>"
         "<fieldset><legend>Status</legend><div id=st>loading…</div></fieldset>"
         "<form method=POST action=/save><fieldset><legend>Favorite teams</legend><div class=teams>");
  for (const char *t : TEAMS) {
    h += "<label><input type=checkbox name=t value=" + String(t);
    if (settings.isFavorite(t)) h += " checked";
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
  h += "<label>Spin speed <input type=number name=rpm min=10 max=250 value=" +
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
         "<form method=POST action=/update enctype=multipart/form-data "
         "onsubmit=\"this.querySelector('[type=submit]').value='Installing, about a minute...'\">"
         "<fieldset><legend>Firmware</legend>Installed build: ");
  h += FIRMWARE_BUILT;
  if (esp_ota_get_next_update_partition(nullptr)) {
    h += F("<br>Update over WiFi: choose the <code>-update.bin</code> file. Keep the light switched on until it restarts.<br>"
           "<input type=file name=f accept=.bin> <input type=submit value=\"Install update\">");
  } else {
    h += F("<br>Updating over WiFi needs the full image flashed once over USB (see README).");
  }
  h += F("</fieldset></form>"
         "<form method=POST action=/reset-wifi onsubmit=\"return confirm('Forget WiFi and reboot into setup mode?')\">"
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
  settings.teams = teams;
  settings.delayS = constrain(server.arg("delay").toInt(), 0, 600);
  settings.durationS = constrain(server.arg("duration").toInt(), 1, 300);
  settings.volume = constrain(server.arg("volume").toInt(), 0, 100);
  settings.livePollS = constrain(server.arg("poll").toInt(), 3, 60);
  settings.sound = server.hasArg("sound");
  settings.pattern = constrain(server.arg("pattern").toInt(), 0, PATTERN_COUNT - 1);
  settings.rpm = constrain(server.arg("rpm").toInt(), 10, 250);
  settings.brightness = constrain(server.arg("bright").toInt(), 10, 100);
  settingsSave();
  nhlResetBaselines();
  redirectHome();
}

static void handleUploadData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    celebrateStop();
    LittleFS.remove(HORN_PATH);  // free the old horn's space first; there is not room for two
    uploadFile = LittleFS.open(HORN_PATH, "w");
  } else if (up.status == UPLOAD_FILE_WRITE && uploadFile) {
    uploadFile.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END && uploadFile) {
    uploadFile.close();
    Serial.printf("[web] horn uploaded, %u bytes\n", up.totalSize);
  }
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
  if (!ok && !updateError.length()) updateError = "no file was received.";
  String h = FPSTR(PAGE_HEAD);
  if (ok) {
    h += F("<meta http-equiv=refresh content=\"25;url=/\"><p>Update installed. The light is restarting; "
           "this page reloads in 25 seconds.</p></body></html>");
  } else {
    h += "<p>Update failed: " + updateError + "</p><p>The light is still running the firmware it had.</p>"
         "<p><a href=/>Back</a></p></body></html>";
  }
  Serial.printf("[update] %s\n", ok ? "installed, restarting" : updateError.c_str());
  server.send(ok ? 200 : 400, "text/html", h);
  if (ok) {
    delay(1000);  // let the page go out
    ESP.restart();
  }
}

void webBegin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/test", HTTP_POST, [] {
    celebrateStart("test from web");
    server.send(204);
  });
  server.on("/test-lights", HTTP_POST, [] {
    towerRun(10000);
    server.send(204);
  });
  server.on("/stop", HTTP_POST, [] {
    celebrateStop();
    server.send(204);
  });
  server.on("/upload", HTTP_POST, redirectHome, handleUploadData);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateData);
  server.on("/delete-horn", HTTP_POST, [] {
    LittleFS.remove(HORN_PATH);
    redirectHome();
  });
  server.on("/reset-wifi", HTTP_POST, [] {
    server.send(200, "text/plain", "WiFi cleared, rebooting into setup mode...");
    delay(500);
    WiFiManager wm;
    wm.resetSettings();
    ESP.restart();
  });
  server.begin();
}

void webLoop() { server.handleClient(); }
