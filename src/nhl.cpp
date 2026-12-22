#include "nhl.h"
#include <ArduinoJson.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <esp_random.h>
#include <atomic>
#include <map>
#include <mutex>
#include "celebrate.h"
#include "config.h"
#include "httpget.h"
#include "settings.h"

// The polling task writes what follows and the loop task reads it, so either
// one holds `lock` while it does. Never hold it while waiting on the network.
static std::mutex lock;
typedef std::lock_guard<std::mutex> Locked;

// What we last believed a favorite team's score to be, keyed by game id +
// home/away side.
struct Known {
  String team;
  int score;
  int lower;            // a lower score the feed has started reporting, or -1
  uint32_t lowerSince;  // millis() when it first did
  bool wasLive;         // the game has been seen in play
  uint32_t liveAt;      // millis() when it last was
};
static std::map<uint64_t, Known> known;
struct Goal {
  uint32_t at;   // millis() when it is celebrated (TV delay)
  String team;
  int score;     // the team's score with this goal
};
static std::vector<Goal> pending;
static std::vector<GameView> favGames;
static String favTeams;              // our own copy; the web page changes the setting
static String lastError = "not polled yet";
static uint32_t nextPoll = 0;
static uint32_t nextScoreboard = 0;  // millis() when the all-games feed is due again

static std::atomic<uint32_t> lastPoll{0}, lastTookMs{0};
static uint8_t fails = 0;            // failed polls in a row; polling task only

// "score/now" answers with a redirect to the current date's feed. Remember
// where it pointed for a few minutes so most polls need a single request.
static String datedPath;
static uint32_t datedPathAt = 0;
static const uint32_t DATED_PATH_TTL_MS = 10UL * 60 * 1000;

// One TLS connection, kept open between polls while a game is on: a new
// handshake costs the C6 a second or more, and a lot of battery over a game.
static NetworkClientSecure *tls = nullptr;
static uint32_t tlsUsedAt = 0;
static const uint32_t NET_IDLE_MS = 6000;         // longest wait for the next bytes
static const uint32_t LINK_MAX_IDLE_MS = 20000;   // older than this: reconnect instead of reusing

// The feed's servers do not all update at the same moment, so one answer can
// show an older, lower score than the answer before it. Only believe a lower
// score (a goal overturned on review) once it has stayed lower this long;
// otherwise the catch-up would replay the goal.
static const uint32_t OVERTURN_CONFIRM_MS = 45000;
// A goal that ends the game can arrive together with the game leaving the
// LIVE state. Still celebrate it if the game was in play this recently.
static const uint32_t FINAL_GOAL_GRACE_MS = 120000;
// While a game is on, how often to re-read the all-games feed (other
// favorites' games starting), and how soon to retry it after a failure.
static const uint32_t SCOREBOARD_HOT_MS = 120000;
static const uint32_t SCOREBOARD_RETRY_MS = 20000;

static bool isLive(const String &state) { return state == "LIVE" || state == "CRIT"; }
// Live or about to start: followed through the game's own small feed.
static bool isHot(const String &state) { return isLive(state) || state == "PRE"; }

static void setError(const String &e) {
  Locked l(lock);
  lastError = e;
}

// Call with `lock` held.
static void scoreSeen(uint32_t gameId, bool home, const String &team, int score, bool live) {
  uint64_t key = ((uint64_t)gameId << 1) | home;
  uint32_t now = millis();
  auto it = known.find(key);
  if (it == known.end()) {
    // First time we see this game: record a baseline, don't celebrate
    // goals that happened before boot.
    known[key] = {team, score, -1, 0, live, now};
    return;
  }
  Known &k = it->second;
  bool inPlay = live || (k.wasLive && now - k.liveAt < FINAL_GOAL_GRACE_MS);
  if (live) {
    k.wasLive = true;
    k.liveAt = now;
  }
  if (score > k.score) {
    if (inPlay) {
      for (int g = k.score + 1; g <= score; g++) {
        pending.push_back({now + settings.delayS * (uint32_t)1000, team, g});
      }
    }
    k.score = score;
    k.lower = -1;
  } else if (score < k.score) {
    if (k.lower != score) {
      k.lower = score;
      k.lowerSince = now;
    } else if (now - k.lowerSince >= OVERTURN_CONFIRM_MS) {
      k.score = score;  // goal overturned on review
      k.lower = -1;
    }
  } else {
    k.lower = -1;
  }
}

static void closeLink() {
  if (tls) tls->stop();
}

static bool openLink() {
  if (!tls) {
    tls = new NetworkClientSecure;
    tls->setInsecure();  // public read-only data; avoids shipping a CA bundle
    tls->setHandshakeTimeout(8);  // seconds
  }
  if (tls->connected() && millis() - tlsUsedAt < LINK_MAX_IDLE_MS) return true;
  tls->stop();
  return tls->connect(NHL_HOST, 443, NET_IDLE_MS);
}

// GETs one path on the NHL server. On a 200 the JSON answer is parsed into
// `doc` through `filter`. Returns the HTTP status, or 0 with lastError set
// when the request itself failed.
static int fetchJson(const String &path, JsonDocument &filter, JsonDocument &doc, String *location) {
  for (int attempt = 0; attempt < 2; attempt++) {
    bool reused = tls && tls->connected() && millis() - tlsUsedAt < LINK_MAX_IDLE_MS;
    if (!openLink()) {
      setError("can't connect to the NHL server");
      return 0;
    }
    HttpReader<NetworkClientSecure> rd(*tls, NET_IDLE_MS);
    HttpHead head;
    if (!httpSendGet(*tls, NHL_HOST, path.c_str()) || !rd.readHead(head)) {
      closeLink();
      if (reused) continue;  // the server had dropped the idle connection: once more on a new one
      setError("no answer from the NHL server");
      return 0;
    }
    tlsUsedAt = millis();
    if (location) *location = head.location;

    DeserializationError err = DeserializationError::Ok;
    if (head.status == 200) err = deserializeJson(doc, rd, DeserializationOption::Filter(filter));
    // Only a body read to its proper end leaves the connection usable.
    if (err || !rd.finish() || !head.keepAlive) closeLink();
    if (err) {
      if (rd.end() == HttpReader<NetworkClientSecure>::TIMEOUT) {
        setError("download stalled after " + String(rd.bodyBytes()) + " bytes");
      } else if (rd.end() == HttpReader<NetworkClientSecure>::CLOSED) {
        setError("connection dropped after " + String(rd.bodyBytes()) + " bytes");
      } else {
        setError(String("JSON: ") + err.c_str());
      }
      return 0;
    }
    return head.status;
  }
  setError("no answer from the NHL server");
  return 0;
}

// The feed sits behind a cache that can hold an answer for about 20 s. A
// query string the cache has not seen makes it ask the NHL's own servers.
static String fresh(const String &path) {
#if NHL_SKIP_CACHE
  return path + "?t=" + String((uint32_t)esp_random(), HEX);
#else
  return path;
#endif
}

static void addGameFilter(JsonObject g) {
  g["id"] = true;
  g["gameState"] = true;
  g["awayTeam"]["abbrev"] = true;
  g["awayTeam"]["score"] = true;
  g["homeTeam"]["abbrev"] = true;
  g["homeTeam"]["score"] = true;
}

// Reads one game object (same shape in both feeds) and checks it for goals.
// False when neither side is a favorite. Call with `lock` held.
static bool readGame(JsonObjectConst game, GameView &v) {
  v.id = game["id"] | 0;
  v.state = game["gameState"] | "";
  v.away = game["awayTeam"]["abbrev"] | "";
  v.home = game["homeTeam"]["abbrev"] | "";
  v.awayScore = game["awayTeam"]["score"] | 0;
  v.homeScore = game["homeTeam"]["score"] | 0;
  bool favAway = teamInList(favTeams, v.away), favHome = teamInList(favTeams, v.home);
  if (!favAway && !favHome) return false;
  bool live = isLive(v.state);
  if (favAway) scoreSeen(v.id, false, v.away, v.awayScore, live);
  if (favHome) scoreSeen(v.id, true, v.home, v.homeScore, live);
  return true;
}

// Today's games for every team: finds the favorites' games. Large (50 KB and
// up on a busy night), so it is only read now and then.
static bool pollScoreboard(bool hot) {
  // The feed is large (goal details, TV info, ...). Keep only what we need.
  JsonDocument filter;
  addGameFilter(filter["games"][0].to<JsonObject>());
  JsonDocument doc;

  bool cached = datedPath.length() && millis() - datedPathAt < DATED_PATH_TTL_MS;
  String path = cached ? datedPath : String(NHL_SCORE_PATH);
  int code = 0;
  for (int hop = 0; hop < 2; hop++) {
    String loc;
    bool dated = !(path == NHL_SCORE_PATH);  // "now" only redirects; no need to ask past the cache
    code = fetchJson(hot && dated ? fresh(path) : path, filter, doc, &loc);
    if (!code) return false;
    if (code != 301 && code != 302 && code != 307 && code != 308) break;
    // Redirects stay on the same server; keep only the path.
    String prefix = String("https://") + NHL_HOST;
    if (loc.startsWith(prefix)) loc = loc.substring(prefix.length());
    int query = loc.indexOf('?');
    if (query >= 0) loc = loc.substring(0, query);
    if (!loc.startsWith("/")) break;
    path = datedPath = loc;
    datedPathAt = millis();
  }
  if (code != 200) {
    setError("HTTP " + String(code));
    datedPath = "";  // ask "now" again next time
    return false;
  }

  Locked l(lock);
  favGames.clear();
  for (JsonObjectConst game : doc["games"].as<JsonArrayConst>()) {
    GameView v;
    if (readGame(game, v)) favGames.push_back(v);
  }
  return true;
}

// One game's own feed: a tenth of the size of the all-games feed, so it is
// quick and seldom cut short.
static bool pollGame(uint32_t id) {
  JsonDocument filter;
  addGameFilter(filter.to<JsonObject>());
  JsonDocument doc;
  char path[64];
  snprintf(path, sizeof(path), NHL_GAME_PATH, (unsigned long)id);
  int code = fetchJson(fresh(path), filter, doc, nullptr);
  if (!code) return false;
  if (code != 200 || (doc["id"] | 0u) != id) {
    setError(code == 200 ? String("unexpected answer for the game") : "HTTP " + String(code));
    return false;
  }
  Locked l(lock);
  GameView v;
  // Not a favorite any more when the teams were changed while this was on its way.
  if (!readGame(doc.as<JsonObjectConst>(), v)) return true;
  for (auto &g : favGames) {
    if (g.id == id) g = v;
  }
  return true;
}

// The favorites' games that are on or about to start.
static std::vector<uint32_t> hotGames() {
  Locked l(lock);
  std::vector<uint32_t> ids;
  for (auto &g : favGames) {
    if (isHot(g.state)) ids.push_back(g.id);
  }
  return ids;
}

static bool poll() {
  std::vector<uint32_t> games = hotGames();
  bool hot = !games.empty(), due;
  {
    Locked l(lock);
    due = (int32_t)(millis() - nextScoreboard) >= 0;
    // Set before asking, so teams changed meanwhile still bring the next one forward.
    if (!hot || due) nextScoreboard = millis() + SCOREBOARD_HOT_MS;
  }
  if (!hot || due) {
    bool ok = pollScoreboard(hot);
    if (!ok) {
      Locked l(lock);
      nextScoreboard = millis() + SCOREBOARD_RETRY_MS;
    }
    // While a game is on, a failed all-games read must not hold up the game's own feed.
    if (ok || !hot) return ok;
  }
  bool ok = true;
  for (uint32_t id : games) {
    if (!pollGame(id)) ok = false;
  }
  return ok;
}

// Call with `lock` held.
static uint32_t pollIntervalMs(bool ok) {
  bool live = false, pre = false;
  for (auto &g : favGames) {
    live |= isLive(g.state);
    pre |= g.state == "PRE";
  }
  if (!ok) {
    if (fails < 255) fails++;
    if (!live && !pre) return 30000;
    return fails <= 3 ? 2000 : fails <= 6 ? 5000 : 15000;  // try again quickly while a game is on
  }
  fails = 0;
  if (live) return settings.livePollS * 1000UL;
  if (pre) return 15000;
  return favGames.empty() ? 300000 : 60000;  // FUT: check each minute for puck drop
}

void nhlPollStep() {
  uint32_t due;
  {
    Locked l(lock);
    due = nextPoll;
  }
  if (WiFi.status() != WL_CONNECTED || (int32_t)(millis() - due) < 0) return;
  uint32_t started = millis();
  bool ok = poll();
  uint32_t ended = millis(), wait;
  lastPoll = ended;
  lastTookMs = ended - started;
  {
    Locked l(lock);
    if (ok) lastError = "";
    wait = pollIntervalMs(ok);
    if (nextPoll == due) nextPoll = ended + wait;   // else the teams changed meanwhile: poll again now
    if (!ok) Serial.printf("[nhl] poll failed: %s\n", lastError.c_str());
  }
  if (wait > LINK_MAX_IDLE_MS) closeLink();  // not worth holding open (or its memory) that long
}

static void nhlTask(void *) {
  for (;;) {
    nhlPollStep();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void nhlBegin() {
  nhlSetTeams(settings.teams);
  // A TLS handshake and a JSON parse need a good deal of stack.
  xTaskCreate(nhlTask, "nhl", 12 * 1024, nullptr, 1, nullptr);
}

void nhlLoop() {
  if (celebrateActive()) return;   // one at a time
  Goal goal;
  {
    Locked l(lock);
    size_t i = 0;
    while (i < pending.size() && (int32_t)(millis() - pending[i].at) < 0) i++;
    if (i == pending.size()) return;
    goal = pending[i];
    pending.erase(pending.begin() + i);
  }
  celebrateStart(goal.team + " goal! (" + String(goal.score) + ")");
}

void nhlSetTeams(const String &teams) {
  Locked l(lock);
  favTeams = teams;
  // Forget the teams that are gone: added back later, their old score would
  // make every goal since then look new.
  for (auto it = known.begin(); it != known.end();) {
    it = teamInList(favTeams, it->second.team) ? std::next(it) : known.erase(it);
  }
  for (size_t i = pending.size(); i-- > 0;) {
    if (!teamInList(favTeams, pending[i].team)) pending.erase(pending.begin() + i);
  }
  for (size_t i = favGames.size(); i-- > 0;) {
    if (!teamInList(favTeams, favGames[i].away) && !teamInList(favTeams, favGames[i].home)) {
      favGames.erase(favGames.begin() + i);
    }
  }
  // Look for the new teams' games right away.
  uint32_t now = millis();
  nextPoll = now == nextPoll ? now - 1 : now;
  nextScoreboard = now;
}

std::vector<GameView> nhlFavoriteGames() {
  Locked l(lock);
  return favGames;
}

String nhlLastError() {
  Locked l(lock);
  return lastError;
}

uint32_t nhlPendingGoals() {
  Locked l(lock);
  return pending.size();
}

uint32_t nhlLastPollMs() { return lastPoll; }
uint32_t nhlLastPollTookMs() { return lastTookMs; }
