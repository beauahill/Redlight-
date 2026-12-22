#include "wifi_link.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include "config.h"
#include "names.h"
#include "settings.h"

// After a power cut the router usually takes longer to start than the light
// does. Keep trying the saved network this long before opening the setup page.
static const uint32_t SAVED_WIFI_TRY_MS = 120000;
static const uint32_t SAVED_WIFI_RETRY_MS = 20000;
static const uint32_t PORTAL_TIMEOUT_S = 180;   // then try the saved network again

static volatile bool ready = false;

static bool joinSaved() {
  uint32_t start = millis();
  while (millis() - start < SAVED_WIFI_TRY_MS) {
    WiFi.disconnect();
    WiFi.begin();
    uint32_t tried = millis();
    while (millis() - tried < SAVED_WIFI_RETRY_MS) {
      if (WiFi.status() == WL_CONNECTED) return true;
      delay(100);
    }
  }
  return false;
}

// True while the running firmware is a WiFi update that has not proved itself.
static bool updateUnproven() {
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
}

static void join() {
  WiFi.setHostname(settings.name.c_str());

  // Each light gets its own setup network, so several can be set up at once.
  uint8_t mac[6];
  char ap[40];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(ap, sizeof(ap), "%s-%02X%02X", AP_NAME, mac[4], mac[5]);

  WiFiManager wm;
  WiFiManagerParameter nameField("name", "Name of this light (its address will be http://NAME.local)",
                                 settings.name.c_str(), NAME_MAX_LEN);
  wm.addParameter(&nameField);
  wm.setSaveParamsCallback([&nameField] {
    char name[NAME_MAX_LEN + 1];
    cleanName(nameField.getValue(), name, HOSTNAME);
    settingsRename(name);
  });
  wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
  wm.setAPClientCheck(true);   // not while a phone is on the setup page

  for (;;) {
    WiFi.mode(WIFI_STA);
    if (wm.getWiFiIsSaved() && joinSaved()) break;
    Serial.printf("[wifi] setup page open on WiFi network %s\n", ap);
    if (wm.startConfigPortal(ap)) break;
    if (updateUnproven()) {
      Serial.println("[wifi] new firmware can't get online, going back to the previous one");
      ESP.restart();
    }
  }
  WiFi.setAutoReconnect(true);
  Serial.printf("[wifi] connected, IP %s\n", WiFi.localIP().toString().c_str());
}

static void wifiTask(void *) {
  join();
  ready = true;
  vTaskDelete(nullptr);
}

void wifiBegin() { xTaskCreate(wifiTask, "wifi-join", 8192, nullptr, 1, nullptr); }

bool wifiReady() { return ready; }

void wifiForget() {
  Serial.println("[wifi] forgetting WiFi and password, restarting");
  settings.password = "";
  settingsSave();
  WiFiManager wm;
  wm.resetSettings();
  ESP.restart();
}
