// PC test for src/httpget.h: feeds it HTTP answers a few bytes at a time, the
// way a slow WiFi link would, and checks what comes out.
//
//   g++ -std=c++17 -I src -I .pio/libdeps/xiao_c6/ArduinoJson/src tools/test_httpget.cpp -o /tmp/test_httpget
//   /tmp/test_httpget
//
// Give it files holding raw HTTP answers (headers + body exactly as sent) to
// parse those as NHL feeds too:  /tmp/test_httpget answer1.http answer2.http
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static uint32_t fakeNow = 0;
static uint32_t millis() { return fakeNow; }
static void delay(uint32_t ms) { fakeNow += ms; }

#include <ArduinoJson.h>
#include "httpget.h"

// A connection that hands over its data in small, uneven pieces, with gaps.
struct FakeClient {
  std::string data, sent;
  size_t pos = 0;
  size_t stallAt = SIZE_MAX;  // no bytes ever arrive past this offset
  size_t dropAt = SIZE_MAX;   // connection drops at this offset
  bool closeAtEnd = false;    // server closes after the last byte
  unsigned step = 0;

  size_t limit() const { return dropAt < data.size() ? dropAt : data.size(); }
  int available() {
    step++;
    if (pos >= limit() || pos >= stallAt) return 0;
    if (step % 3 == 0) return 0;  // a gap: nothing has arrived yet
    size_t n = 1 + (step * 7) % 23;
    size_t most = (stallAt < limit() ? stallAt : limit()) - pos;
    return (int)(n < most ? n : most);
  }
  int read(uint8_t *buf, size_t n) {
    size_t most = limit() - pos;
    if (n > most) n = most;
    memcpy(buf, data.data() + pos, n);
    pos += n;
    return (int)n;
  }
  size_t write(const uint8_t *buf, size_t n) {
    sent.append((const char *)buf, n);
    return n;
  }
  bool connected() {
    if (pos >= dropAt) return false;
    return !(closeAtEnd && pos >= data.size());
  }
};

typedef HttpReader<FakeClient> Reader;
static int failures = 0;

static void check(bool ok, const char *what) {
  printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

static std::string chunked(const std::string &body, size_t size) {
  std::string out;
  char head[16];
  for (size_t i = 0; i < body.size(); i += size) {
    std::string part = body.substr(i, size);
    snprintf(head, sizeof(head), "%zx\r\n", part.size());
    out += head + part + "\r\n";
  }
  return out + "0\r\n\r\n";
}

static void addGameFilter(JsonObject g) {
  g["id"] = true;
  g["gameState"] = true;
  g["awayTeam"]["abbrev"] = true;
  g["awayTeam"]["score"] = true;
  g["homeTeam"]["abbrev"] = true;
  g["homeTeam"]["score"] = true;
}

static const std::string GAME =
    "{\"id\":2026020584,\"season\":20262027,\"venue\":{\"default\":\"Ball Arena\"},"
    "\"gameState\":\"LIVE\",\"awayTeam\":{\"id\":55,\"abbrev\":\"SEA\",\"score\":1,\"sog\":8},"
    "\"homeTeam\":{\"id\":21,\"abbrev\":\"COL\",\"score\":2,\"sog\":10},"
    "\"summary\":{\"scoring\":[{\"goals\":[{\"name\":\"A\"},{\"name\":\"B\"},{\"name\":\"C\"}]}]}}";

static bool parseGame(Reader &rd, int away, int home) {
  JsonDocument filter, doc;
  addGameFilter(filter.to<JsonObject>());
  DeserializationError err = deserializeJson(doc, rd, DeserializationOption::Filter(filter));
  return !err && doc["id"] == 2026020584u && doc["gameState"] == "LIVE" &&
         doc["awayTeam"]["abbrev"] == "SEA" && doc["awayTeam"]["score"] == away &&
         doc["homeTeam"]["abbrev"] == "COL" && doc["homeTeam"]["score"] == home;
}

static void builtIn() {
  printf("request\n");
  {
    FakeClient c;
    check(httpSendGet(c, "example.org", "/v1/x?t=1"), "sent");
    check(c.sent.rfind("GET /v1/x?t=1 HTTP/1.1\r\nHost: example.org\r\n", 0) == 0, "request line and host");
    check(c.sent.size() > 4 && c.sent.substr(c.sent.size() - 4) == "\r\n\r\n", "ends with a blank line");
  }

  printf("chunked answer, then a second answer on the same connection\n");
  {
    FakeClient c;
    std::string second = GAME;
    second.replace(second.find("\"score\":2"), 9, "\"score\":3");
    c.data = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nTransfer-Encoding: chunked\r\n"
             "Connection: keep-alive\r\n\r\n" + chunked(GAME, 37);
    Reader a(c, 6000);
    HttpHead h;
    check(a.readHead(h) && h.status == 200 && h.chunked && h.keepAlive && h.length == -1, "headers");
    check(parseGame(a, 1, 2), "parsed through the chunk framing");
    check(a.finish() && a.end() == Reader::DONE, "body read to its end");
    check(a.bodyBytes() == GAME.size() && c.pos == c.data.size(), "body byte count, nothing left over");
    // The server only answers the next request once it has been sent.
    c.data += "HTTP/1.1 200 OK\r\ncontent-length: " + std::to_string(second.size()) + "\r\n\r\n" + second;
    Reader b(c, 6000);
    HttpHead h2;
    check(b.readHead(h2) && h2.status == 200 && !h2.chunked && h2.length == (long)second.size(), "second headers");
    check(parseGame(b, 1, 3), "second answer parsed");
    check(b.finish() && c.pos == c.data.size(), "nothing left over");
  }

  printf("HTTP/1.0 answer that ends when the server closes\n");
  {
    FakeClient c;
    c.data = "HTTP/1.0 200 OK\r\nConnection: close\r\n\r\n" + GAME;
    c.closeAtEnd = true;
    Reader rd(c, 6000);
    HttpHead h;
    check(rd.readHead(h) && h.status == 200 && !h.keepAlive && h.length == -1, "headers");
    check(parseGame(rd, 1, 2), "parsed");
    check(rd.finish(), "the close counts as the end");
  }

  printf("redirect\n");
  {
    FakeClient c;
    c.data = "HTTP/1.1 307 Temporary Redirect\r\nContent-Length: 0\r\n"
             "Location: https://example.org/v1/score/2026-12-20\r\n\r\n";
    Reader rd(c, 6000);
    HttpHead h;
    check(rd.readHead(h) && h.status == 307, "status");
    check(!strcmp(h.location, "https://example.org/v1/score/2026-12-20"), "location");
    check(rd.finish() && h.keepAlive, "empty body, connection still usable");
  }

  printf("answer cut off part-way\n");
  {
    FakeClient c;
    c.data = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + chunked(GAME, 64);
    c.dropAt = c.data.size() - 120;
    Reader rd(c, 6000);
    HttpHead h;
    JsonDocument doc;
    check(rd.readHead(h), "headers");
    check(deserializeJson(doc, rd) == DeserializationError::IncompleteInput, "parser reports IncompleteInput");
    check(rd.end() == Reader::CLOSED && !rd.finish(), "reader knows the connection dropped");
  }

  printf("answer that stalls\n");
  {
    FakeClient c;
    c.data = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + chunked(GAME, 64);
    c.stallAt = 150;
    Reader rd(c, 6000);
    HttpHead h;
    JsonDocument doc;
    uint32_t before = fakeNow;
    check(rd.readHead(h), "headers");
    check(deserializeJson(doc, rd) == DeserializationError::IncompleteInput, "parser reports IncompleteInput");
    check(rd.end() == Reader::TIMEOUT, "reader knows it timed out");
    check(fakeNow - before >= 6000 && fakeNow - before < 7000, "gave up after the idle time, not before");
  }

  printf("no answer at all, and garbage\n");
  {
    FakeClient c;
    Reader rd(c, 6000);
    HttpHead h;
    check(!rd.readHead(h) && rd.end() == Reader::TIMEOUT, "silence times out");
    FakeClient g;
    g.data = "<html>not http</html>\r\n\r\n";
    Reader rg(g, 6000);
    check(!rg.readHead(h) && rg.end() == Reader::BAD, "garbage is refused");
  }
}

// Parses a captured NHL answer the way the firmware does and prints the games.
static void parseFile(const char *name) {
  std::ifstream f(name, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  FakeClient c;
  c.data = ss.str();
  c.closeAtEnd = true;
  Reader rd(c, 6000);
  HttpHead h;
  printf("%s (%zu bytes on the wire)\n", name, c.data.size());
  if (!rd.readHead(h)) {
    check(false, "headers");
    return;
  }
  printf("  status %d, %s, location '%s'\n", h.status,
         h.chunked ? "chunked" : h.length >= 0 ? "content-length" : "until close", h.location);
  bool board = c.data.find("\"games\":[") != std::string::npos;
  JsonDocument filter, doc;
  if (board) addGameFilter(filter["games"][0].to<JsonObject>());
  else addGameFilter(filter.to<JsonObject>());
  DeserializationError err = DeserializationError::Ok;
  if (h.status == 200) err = deserializeJson(doc, rd, DeserializationOption::Filter(filter));
  check(!err, err ? err.c_str() : "parsed");
  check(rd.finish() && c.pos == c.data.size(), "body read to its exact end");
  if (h.status != 200) return;
  auto show = [](JsonObjectConst g) {
    printf("  %u %s %s %d @ %s %d\n", g["id"] | 0u, g["gameState"] | "?", g["awayTeam"]["abbrev"] | "?",
           g["awayTeam"]["score"] | 0, g["homeTeam"]["abbrev"] | "?", g["homeTeam"]["score"] | 0);
  };
  if (board) {
    for (JsonObjectConst g : doc["games"].as<JsonArrayConst>()) show(g);
  } else {
    show(doc.as<JsonObjectConst>());
  }
  printf("  kept %zu bytes of JSON from a %zu byte body\n", measureJson(doc), rd.bodyBytes());
}

int main(int argc, char **argv) {
  builtIn();
  for (int i = 1; i < argc; i++) parseFile(argv[i]);
  printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
  return failures ? 1 : 0;
}
