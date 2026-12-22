#include "tower.h"
#include <math.h>
#include "config.h"
#include "settings.h"

const char *const PATTERN_NAMES[PATTERN_COUNT] = {"Lighthouse", "Spin", "Chase", "Strobe", "Alternate"};

// Lighthouse beam sharpness: level = cos(angle from the beam)^N. With six
// banks 60 deg apart, N = 11 gives a ~40 deg wide flash per bank and leaves
// both neighbours nearly dark halfway between them.
static const float BEAM_SHARPNESS = 11.0f;

static const uint8_t PINS[] = {LIGHT_PINS};
static const uint8_t COUNT = sizeof(PINS) / sizeof(PINS[0]);
static bool pwm[COUNT];
static volatile uint32_t offAt = 0;
static volatile bool running = false;
static TaskHandle_t task = nullptr;

// level: 0.0 (off) .. 1.0 (full), scaled by the brightness setting.
static void setLevel(uint8_t i, float level) {
  if (pwm[i]) {
    // Square the level so the fade looks linear to the eye.
    uint32_t duty = (uint32_t)(level * level * settings.brightness * 2.55f + 0.5f);
    ledcWrite(PINS[i], LIGHT_ACTIVE_HIGH ? duty : 255 - duty);
  } else {
    bool on = level >= 0.5f;
    digitalWrite(PINS[i], on == LIGHT_ACTIVE_HIGH ? HIGH : LOW);
  }
}

static void allOff() {
  for (uint8_t i = 0; i < COUNT; i++) setLevel(i, 0);
}

static void frame(uint32_t t) {
  uint32_t revMs = 60000UL / (settings.rpm ? settings.rpm : 1);
  if (revMs < MIN_FLASH_MS) revMs = MIN_FLASH_MS;   // every light flashes once per turn
  float phase = (float)(t % revMs) / revMs;   // 0..1 around the ring

  switch (settings.pattern) {
    case PATTERN_LIGHTHOUSE:
    default: {
      // A single beam sweeping around the ring, like a rotating reflector.
      float beam = phase * 2.0f * (float)M_PI;
      for (uint8_t i = 0; i < COUNT; i++) {
        float off = beam - 2.0f * (float)M_PI * i / COUNT;
        float c = cosf(off);
        setLevel(i, c > 0 ? powf(c, BEAM_SHARPNESS) : 0.0f);
      }
      break;
    }
    case PATTERN_SPIN: {
      // Bright head with a tail about 1.5 lights long behind it.
      float head = phase * COUNT;
      for (uint8_t i = 0; i < COUNT; i++) {
        float behind = fmodf(head - i + COUNT, COUNT);
        float level = behind < 1.0f ? 1.0f : fmaxf(0.0f, 1.0f - (behind - 1.0f) / 1.5f);
        setLevel(i, level);
      }
      break;
    }
    case PATTERN_CHASE: {
      uint8_t on = (uint8_t)(phase * COUNT) % COUNT;
      for (uint8_t i = 0; i < COUNT; i++) setLevel(i, i == on ? 1 : 0);
      break;
    }
    case PATTERN_STROBE: {
      // Short bursts: on for the first 25% of each flash period.
      uint32_t periodMs = revMs / 2 < MIN_FLASH_MS ? MIN_FLASH_MS : revMs / 2;
      bool on = (t % periodMs) < periodMs / 4;
      for (uint8_t i = 0; i < COUNT; i++) setLevel(i, on);
      break;
    }
    case PATTERN_ALTERNATE: {
      bool odd = phase >= 0.5f;
      for (uint8_t i = 0; i < COUNT; i++) setLevel(i, (i & 1) == odd);
      break;
    }
  }
}

static void towerTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    uint32_t start = millis();
    while (running && (int32_t)(millis() - offAt) < 0) {
      frame(millis() - start);
      vTaskDelay(pdMS_TO_TICKS(5));
    }
    running = false;
    allOff();
  }
}

void towerBegin() {
  for (uint8_t i = 0; i < COUNT; i++) {
    pinMode(PINS[i], OUTPUT);
    pwm[i] = ledcAttach(PINS[i], 1000, 8);
    if (!pwm[i]) Serial.printf("[tower] no PWM channel for GPIO %u, using on/off\n", PINS[i]);
  }
  allOff();
  xTaskCreate(towerTask, "tower", 3072, nullptr, 4, &task);
  Serial.printf("[tower] %u lights\n", COUNT);
}

void towerRun(uint32_t durationMs) {
  offAt = millis() + durationMs;
  if (!running) {
    running = true;
    xTaskNotifyGive(task);
  }
}

void towerStop() { running = false; }

void towerFlash(uint8_t times) {
  towerStop();
  vTaskDelay(pdMS_TO_TICKS(30));   // the animation task turns its lights off first
  for (uint8_t n = 0; n < times; n++) {
    for (uint8_t i = 0; i < COUNT; i++) setLevel(i, 1);
    vTaskDelay(pdMS_TO_TICKS(150));
    allOff();
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}
bool towerActive() { return running; }
uint8_t towerLightCount() { return COUNT; }
