// PC test for src/tower.cpp: no pattern flashes more than three times a
// second at any speed. Run by tools/run_tests.sh.
#include "../src/tower.cpp"   // for its static frame()
ARDUINO_STUBS

Settings settings;

// Most flashes in any one second of a 12 s run, over single lights and all together.
static int worstRate(int pattern, int rpm) {
  settings.pattern = pattern;
  settings.rpm = rpm;
  settings.brightness = 100;
  int worst = 0;
  std::vector<uint32_t> starts[COUNT + 1];
  bool on[COUNT + 1] = {};
  for (uint32_t t = 0; t < 12000; t += 5) {
    frame(t);
    int sum = 0;
    for (int i = 0; i <= COUNT; i++) {
      int level = i < COUNT ? fakeDuty[PINS[i]] : sum / COUNT;
      sum += level;
      if (!on[i] && level > 140) {
        on[i] = true;
        starts[i].push_back(t);
      } else if (on[i] && level < 70) {
        on[i] = false;
      }
    }
  }
  for (auto &s : starts) {
    for (size_t a = 0; a < s.size(); a++) {
      int n = 0;
      while (a + n < s.size() && s[a + n] - s[a] < 1000) n++;
      worst = std::max(worst, n);
    }
  }
  return worst;
}

int main() {
  for (int i = 0; i < COUNT; i++) pwm[i] = true;
  for (int p = 0; p < PATTERN_COUNT; p++) {
    int worst = 0;
    for (int rpm : {10, 60, 90, 120, 150, 165, 180, 250}) worst = std::max(worst, worstRate(p, rpm));
    char what[80];
    snprintf(what, sizeof(what), "%s: at most %d flashes in a second", PATTERN_NAMES[p], worst);
    check(worst >= 1 && worst <= 3, what);
  }
  return finish();
}
