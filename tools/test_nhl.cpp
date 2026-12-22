// PC test for src/nhl.cpp: plays scripted games through the real polling and
// goal code. Run by tools/run_tests.sh.
#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <thread>
#include "celebrate.h"
#include "nhl.h"
#include "settings.h"
ARDUINO_STUBS

FakeWiFi WiFi;
Settings settings;
static std::vector<std::string> fired;
bool celebrateActive() { return false; }
void celebrateStart(const String &r) { fired.push_back(r.s); }

// The pretend NHL server: one game, STL at COL.
static std::string state = "FUT";
static std::atomic<int> col{0}, stl{0};
static std::atomic<bool> serverDown{false};
std::string serve(const std::string &path) {
  if (serverDown) return "HTTP/1.1 503 Busy\r\nContent-Length: 0\r\n\r\n";
  if (path.find("/score/now") != std::string::npos)
    return "HTTP/1.1 307 Moved\r\nLocation: /v1/score/2026-12-22\r\nContent-Length: 0\r\n\r\n";
  char g[256];
  snprintf(g, sizeof(g),
           "{\"id\":2026020590,\"gameState\":\"%s\",\"awayTeam\":{\"abbrev\":\"STL\",\"score\":%d},"
           "\"homeTeam\":{\"abbrev\":\"COL\",\"score\":%d}}",
           state.c_str(), (int)stl, (int)col);
  std::string body = path.find("/v1/score/") == 0 ? std::string("{\"games\":[") + g + "]}" : g;
  return "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

static void run(int seconds) {
  uint32_t end = fakeNow + seconds * 1000;
  while ((int32_t)(fakeNow - end) < 0) {
    nhlPollStep();
    nhlLoop();
    fakeNow += 20;
  }
}

static void newGame(const char *teams, int delayS) {
  state = "LIVE";
  col = stl = 0;
  settings.teams = teams;
  settings.delayS = delayS;
  settings.livePollS = 5;
  nhlSetTeams("");
  nhlSetTeams(teams);
  run(30);
  fired.clear();
}

int main() {
  newGame("COL", 0);
  col = 1; run(20);
  check(fired.size() == 1 && fired[0] == "COL goal! (1)", "a goal is celebrated once");
  stl = 1; run(20);
  check(fired.size() == 1, "the other team's goal is not");
  col = 3; run(20);
  check(fired.size() == 3 && fired[1] == "COL goal! (2)" && fired[2] == "COL goal! (3)", "two goals between polls give two");
  col = 2; run(10); col = 3; run(20);
  check(fired.size() == 3, "a flicker back to an older score does not replay a goal");
  state = "FINAL"; col = 4; run(120);
  check(fired.size() == 4, "a shootout winner that arrives with FINAL counts");

  newGame("COL", 45);
  col = 1; run(10);
  check(nhlPendingGoals() == 1 && fired.empty(), "with a TV delay the goal waits");
  settings.volume = 20;            // what saving another setting does now: nothing to the goals
  nhlSetTeams("COL,BOS"); run(60);
  check(fired.size() == 1, "adding a team while it waits does not lose it");

  newGame("COL", 0);
  run(3); col = 1; nhlSetTeams("COL,BOS"); run(30);
  check(fired.size() == 1, "nor a goal scored just before the teams are changed");

  newGame("COL", 45);
  col = 1; run(10); nhlSetTeams("BOS"); run(60);
  check(fired.empty() && nhlFavoriteGames().empty(), "a team that was removed no longer sets it off");
  col = 3; nhlSetTeams("COL"); run(60);
  check(fired.empty(), "and adding it back does not celebrate what was missed");

  newGame("COL", 0);
  serverDown = true; run(60); col = 1;
  check(nhlLastError() == "HTTP 503", "a server error is reported");
  serverDown = false; run(20);
  check(fired.size() == 1 && nhlLastError() == "", "and the goal still counts once it answers again");

  // Both tasks at once, for the thread checker (run_tests.sh builds this with it).
  newGame("COL", 0);
  std::atomic<bool> done{false};
  std::thread poller([&] { while (!done) { nhlPollStep(); fakeNow += 1500; } });
  for (int i = 0; i < 3000; i++) {
    nhlLoop();
    nhlSetTeams(i & 1 ? "COL,STL" : "COL");
    nhlFavoriteGames(); nhlLastError(); nhlPendingGoals(); nhlLastPollMs(); nhlLastPollTookMs();
    if (i % 100 == 0) col++;
  }
  done = true;
  poller.join();
  check(true, "polling and the loop can run at the same time");
  return finish();
}
