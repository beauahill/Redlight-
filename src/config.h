#pragma once

// ---------------------------------------------------------------------------
// Pin map. Override any of these with -D PIN_xxx=N in platformio.ini.
// Chosen to avoid strapping, USB and flash pins on each chip.
// ---------------------------------------------------------------------------
#if defined(CONFIG_IDF_TARGET_ESP32C6)
  #ifndef LIGHT_PINS
  #define LIGHT_PINS     17, 1, 16, 18, 22, 23 // tower lights, in order around the ring
  #endif
  #ifndef PIN_VBAT
  #define PIN_VBAT       2    // battery sense via 100k/100k divider (ADC1)
  #endif
  #ifndef PIN_I2S_BCLK
  #define PIN_I2S_BCLK   19   // MAX98357A BCLK
  #endif
  #ifndef PIN_I2S_LRC
  #define PIN_I2S_LRC    20   // MAX98357A LRC / WS
  #endif
  #ifndef PIN_I2S_DOUT
  #define PIN_I2S_DOUT   21   // MAX98357A DIN
  #endif
  #ifndef PIN_BUTTONS_ADC
  #define PIN_BUTTONS_ADC 0   // TEST / VOL+ / VOL- resistor ladder (ADC1)
  #endif
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
  #ifndef LIGHT_PINS
  #define LIGHT_PINS     0, 1, 3, 7, 10, 20
  #endif
  #ifndef PIN_I2S_BCLK
  #define PIN_I2S_BCLK   4
  #endif
  #ifndef PIN_I2S_LRC
  #define PIN_I2S_LRC    5
  #endif
  #ifndef PIN_I2S_DOUT
  #define PIN_I2S_DOUT   6
  #endif
  #ifndef PIN_BUTTON
  #define PIN_BUTTON     21
  #endif
  #ifndef PIN_VBAT
  #define PIN_VBAT       -1   // no spare ADC pin in this map
  #endif
#else
  #error "Unsupported target: build for esp32c3 or esp32c6"
#endif

// Each light pin drives one channel of a TBD62083A/ULN2803A driver. Up to 6
// lights get smooth PWM fading (both chips have 6 LEDC channels); any extra
// lights fall back to plain on/off. Reorder LIGHT_PINS to match the physical
// order around the tower so the spin goes the right way.
//
// Set to 0 if your driver turns a light on with a LOW signal.
#ifndef LIGHT_ACTIVE_HIGH
#define LIGHT_ACTIVE_HIGH 1
#endif

// Button ladder on PIN_BUTTONS_ADC: 10k pull-up to 3V3, TEST shorts to GND,
// VOL+ through 2.2k (~0.6 V), VOL- through 6.8k (~1.3 V). Thresholds in mV.
#define BTN_TEST_MAX_MV   300
#define BTN_VOLUP_MAX_MV  950
#define BTN_VOLDN_MAX_MV  2000
#define VOLUME_STEP       10

// Battery sense: VBAT -> 100k -> PIN_VBAT -> 100k -> GND (1S Li-ion, max 4.2 V).
#ifndef VBAT_DIVIDER
#define VBAT_DIVIDER 2.0f
#endif
#define VBAT_LOW_MV  3400   // web page warns below this
#define VBAT_PRESENT_MV 2500  // below this there is no battery on the pin, only noise

// ---------------------------------------------------------------------------
// Defaults (all editable later from the web page, stored in flash)
// ---------------------------------------------------------------------------
#define DEFAULT_TEAMS          "COL"   // comma-separated NHL abbreviations
#define DEFAULT_DELAY_S        0       // TV/stream delay before celebrating
#define DEFAULT_DURATION_S     20      // how long the light spins
#define DEFAULT_VOLUME         70      // 0-100
#define DEFAULT_LIVE_POLL_S    5       // poll rate while a favorite is playing
#define DEFAULT_PATTERN        0       // see LightPattern in tower.h
#define DEFAULT_RPM            90      // revolutions per minute of the spin
#define MAX_RPM                165     // a turn takes just over MIN_FLASH_MS
// Shortest time from one flash to the next: no more than 3 flashes a second,
// the usual limit for people with photosensitive epilepsy (red is the worst color).
#define MIN_FLASH_MS           360     // with room for the trail Spin starts with
#define DEFAULT_BRIGHTNESS     80      // max PWM %, keeps the strips' 20 ohm resistors cool

#define HOSTNAME               "goallight"   // name until it is changed: http://goallight.local
#define AP_NAME                "GoalLight-Setup"   // plus the last 4 digits of the WiFi address
#define ADMIN_USER             "admin"       // user name that goes with the light's password
#define MIN_PASSWORD_LEN       8
#define WIFI_HOLD_MS           10000   // hold TEST this long to forget WiFi
#define HORN_PATH              "/horn.wav"

#define NHL_HOST               "api-web.nhle.com"
#define NHL_SCORE_PATH         "/v1/score/now"                 // every game today; finds the favorites' games
#define NHL_GAME_PATH          "/v1/gamecenter/%lu/landing"    // one game; polled while it is on
// The feed is served through a cache that can be up to 20 s old. 1 = ask
// past it while a favorite's game is on (about 10 s sooner on average).
#define NHL_SKIP_CACHE         1
