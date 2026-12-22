// Redlight: ESP32-C3/C6 goal light for a repurposed light-tower housing.
// Spins the light and plays a horn when a favorite NHL team scores.
//
// The loop task runs the buttons and the web page and starts celebrations.
// Everything that can wait on the network has its own task (wifi_link.cpp,
// nhl.cpp), so a slow connection never holds up a button.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include "battery.h"
#include "buttons.h"
#include "celebrate.h"
#include "config.h"
#include "nhl.h"
#include "settings.h"
#include "web.h"
#include "wifi_link.h"

// After an update over WiFi, the bootloader goes back to the previous
// firmware unless the new one confirms that it works. Hold that confirmation
// until the light has reached WiFi and the web page is up, so a build that cannot
// get that far (and so could not take another update) is undone at its next restart.
extern "C" bool verifyRollbackLater() { return true; }

static bool online = false;

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[boot] Redlight goal light");

  buttonsBegin();
  settingsLoad();
  celebrateBegin();
  wifiBegin();
}

static void goOnline() {
  online = true;
  if (MDNS.begin(settings.name.c_str())) MDNS.addService("http", "tcp", 80);
  webBegin();
  nhlBegin();
  esp_ota_mark_app_valid_cancel_rollback();  // this firmware works: keep it
  Serial.printf("[web] open http://%s.local or http://%s\n", settings.name.c_str(),
                WiFi.localIP().toString().c_str());
}

void loop() {
  buttonsLoop();
  batteryLoop();
  if (online) {
    webLoop();
    nhlLoop();
  } else if (wifiReady()) {
    goOnline();
  }
  delay(5);
}
