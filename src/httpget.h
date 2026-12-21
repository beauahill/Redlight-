#pragma once
// A small HTTP/1.1 GET for one job: reading a JSON answer straight off an open
// connection without holding it in memory, and leaving that connection ready
// for the next request.
//
// It only needs a client with available(), read(buf, n), write(buf, n) and
// connected(), plus millis() and delay(), so it also builds on a PC for
// tools/test_httpget.cpp.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

struct HttpHead {
  int status = 0;
  long length = -1;        // Content-Length, or -1 when the server gave none
  bool chunked = false;
  bool keepAlive = true;   // false when the server will close after this answer
  char location[200] = ""; // where a redirect points
};

template <class Client>
bool httpSendGet(Client &c, const char *host, const char *path) {
  char req[420];
  int n = snprintf(req, sizeof(req),
                   "GET %s HTTP/1.1\r\n"
                   "Host: %s\r\n"
                   "User-Agent: goal-light/1.0 (ESP32)\r\n"
                   "Accept: application/json\r\n"
                   "Accept-Encoding: identity\r\n"
                   "Connection: keep-alive\r\n\r\n",
                   path, host);
  if (n <= 0 || n >= (int)sizeof(req)) return false;
  return c.write((const uint8_t *)req, (size_t)n) == (size_t)n;
}

// Reads one answer. Also the reader that ArduinoJson pulls the body through:
// read() and readBytes() hand out the body with the chunk framing removed.
template <class Client>
class HttpReader {
 public:
  enum End {
    OPEN,     // body still coming
    DONE,     // body ended the way the headers said it would
    TIMEOUT,  // nothing arrived for idleMs
    CLOSED,   // connection dropped part-way
    BAD       // answer did not look like HTTP
  };

  HttpReader(Client &c, uint32_t idleMs) : c_(c), idleMs_(idleMs) {}

  // Status line and headers. False on a timeout, a drop or garbage.
  bool readHead(HttpHead &h) {
    char line[320];
    if (!readLine(line, sizeof(line))) return false;
    int minor = 1;
    if (sscanf(line, "HTTP/1.%d %d", &minor, &h.status) != 2 || h.status < 100) {
      end_ = BAD;
      return false;
    }
    h.keepAlive = minor >= 1;
    for (int i = 0; i < 80; i++) {
      if (!readLine(line, sizeof(line))) return false;
      if (!line[0]) {  // blank line: headers are over
        head_ = h;
        bool noBody = h.status == 204 || h.status == 304 || (h.status >= 100 && h.status < 200);
        left_ = h.chunked ? 0 : h.length;
        if (noBody || (!h.chunked && h.length == 0)) end_ = DONE;
        return true;
      }
      char *value = strchr(line, ':');
      if (!value) continue;
      *value++ = 0;
      while (*value == ' ' || *value == '\t') value++;
      if (!strcasecmp(line, "content-length")) {
        h.length = atol(value);
      } else if (!strcasecmp(line, "transfer-encoding")) {
        h.chunked = containsWord(value, "chunked");
      } else if (!strcasecmp(line, "connection")) {
        if (containsWord(value, "close")) h.keepAlive = false;
      } else if (!strcasecmp(line, "location")) {
        strncpy(h.location, value, sizeof(h.location) - 1);
        h.location[sizeof(h.location) - 1] = 0;
      }
    }
    end_ = BAD;  // absurd number of headers
    return false;
  }

  // Next body byte, or -1 when the body is over (see end() for why).
  int read() {
    if (end_ != OPEN) return -1;
    if (head_.chunked) {
      if (left_ == 0 && !nextChunk()) return -1;
    } else if (head_.length >= 0) {
      if (left_ == 0) {
        end_ = DONE;
        return -1;
      }
    }
    int b = raw();
    if (b < 0) {
      // With neither a length nor chunks, the close is how the body ends.
      if (end_ == CLOSED && !head_.chunked && head_.length < 0) end_ = DONE;
      return -1;
    }
    body_++;
    if (head_.chunked || head_.length >= 0) left_--;
    return b;
  }

  size_t readBytes(char *out, size_t n) {
    size_t got = 0;
    while (got < n) {
      int b = read();
      if (b < 0) break;
      out[got++] = (char)b;
    }
    return got;
  }

  // Reads and drops whatever is left of the body. True when it ended cleanly,
  // which is what makes the connection safe to use again.
  bool finish() {
    while (read() >= 0) {}
    return end_ == DONE;
  }

  End end() const { return end_; }
  size_t bodyBytes() const { return body_; }

 private:
  static bool containsWord(const char *s, const char *word) {
    size_t n = strlen(word);
    for (; *s; s++) {
      if (!strncasecmp(s, word, n)) return true;
    }
    return false;
  }

  // Refills the buffer, waiting up to idleMs for the next bytes.
  bool fill() {
    uint32_t start = millis();
    for (;;) {
      int n = c_.available();
      if (n > 0) {
        if (n > (int)sizeof(buf_)) n = sizeof(buf_);
        n = c_.read(buf_, (size_t)n);
        if (n > 0) {
          pos_ = 0;
          len_ = (size_t)n;
          return true;
        }
      }
      if (!c_.connected()) {
        if (c_.available() > 0) continue;  // last bytes arrived with the close
        end_ = CLOSED;
        return false;
      }
      if ((uint32_t)(millis() - start) > idleMs_) {
        end_ = TIMEOUT;
        return false;
      }
      delay(2);
    }
  }

  int raw() {
    if (pos_ == len_ && !fill()) return -1;
    return buf_[pos_++];
  }

  // One CRLF-terminated line, without the line ending. Over-long lines are cut.
  bool readLine(char *out, size_t size) {
    size_t n = 0;
    for (;;) {
      int b = raw();
      if (b < 0) return false;
      if (b == '\n') break;
      if (b != '\r' && n + 1 < size) out[n++] = (char)b;
    }
    out[n] = 0;
    return true;
  }

  // Reads the size line of the next chunk. False at the end of the body.
  bool nextChunk() {
    char line[40];
    if (started_ && !readLine(line, sizeof(line))) return false;  // CRLF after the last chunk's data
    started_ = true;
    if (!readLine(line, sizeof(line))) return false;
    char *stop = nullptr;
    long size = strtol(line, &stop, 16);
    if (stop == line || size < 0) {
      end_ = BAD;
      return false;
    }
    if (size == 0) {
      // Last chunk: skip any trailer lines up to the blank one.
      for (int i = 0; i < 20; i++) {
        if (!readLine(line, sizeof(line))) return false;
        if (!line[0]) {
          end_ = DONE;
          return false;
        }
      }
      end_ = BAD;
      return false;
    }
    left_ = size;
    return true;
  }

  Client &c_;
  uint32_t idleMs_;
  HttpHead head_;
  End end_ = OPEN;
  uint8_t buf_[512];
  size_t pos_ = 0, len_ = 0;
  long left_ = 0;         // bytes left in this chunk, or in the whole body
  bool started_ = false;  // a chunk has been read
  size_t body_ = 0;
};
