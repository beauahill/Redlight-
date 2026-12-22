#pragma once
#include "Arduino.h"
#define WL_CONNECTED 3
struct FakeWiFi {
  int status() { return WL_CONNECTED; }
  int RSSI() { return -60; }
};
extern FakeWiFi WiFi;
