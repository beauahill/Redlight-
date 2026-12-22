#pragma once
#include <Arduino.h>
#include <vector>

// Polls the public NHL score feed and reports goals by favorite teams. The
// polling runs in its own task: a slow answer can take ten seconds or more, and
// the buttons and the web page must not wait for it. Everything here may be
// called from the loop task at any time.
struct GameView {
  uint32_t id;
  String away, home, state;
  int awayScore, homeScore;
};

void nhlBegin();                // start polling; call once, when WiFi is up
void nhlLoop();                 // call every loop; starts the celebrations that are due
void nhlSetTeams(const String &teams);   // "COL,BOS"; keeps what is known about teams that stay
std::vector<GameView> nhlFavoriteGames();
String nhlLastError();
uint32_t nhlLastPollMs();
uint32_t nhlLastPollTookMs();
uint32_t nhlPendingGoals();

// One round of the polling task: polls if a poll is due. Only nhl.cpp's own
// task and the PC tests call this.
void nhlPollStep();
