#pragma once
#include "Arduino.h"
#include <map>
// A web server without a network: a test calls request() and looks at the answer.
enum HTTPMethod { HTTP_GET, HTTP_POST };
enum HTTPAuthMethod { BASIC_AUTH, DIGEST_AUTH };
enum HTTPUploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload {
  HTTPUploadStatus status;
  size_t totalSize, currentSize;
  uint8_t buf[1436];
};
class WebServer {
 public:
  typedef std::function<void()> Handler;
  struct Route { Handler handler, upload; };
  std::map<std::pair<std::string, int>, Route> routes;
  static WebServer *instance;
  explicit WebServer(int) { instance = this; }
  void on(const char *p, HTTPMethod m, Handler h, Handler u = nullptr) { routes[{p, m}] = {h, u}; }
  void collectHeaders(const char **h, size_t n) { for (size_t i = 0; i < n; i++) collected.push_back(h[i]); }
  void begin() {}
  void handleClient() {}

  // What the handlers use.
  String header(const char *n) { for (auto &c : collected) if (c == n) return headers[n]; return ""; }
  String hostHeader() { return host; }
  int args() { return (int)fields.size(); }
  String argName(int i) { return fields[i].first; }
  String arg(int i) { return fields[i].second; }
  String arg(const char *n) { for (auto &f : fields) if (f.first == n) return f.second; return ""; }
  bool hasArg(const char *n) { for (auto &f : fields) if (f.first == n) return true; return false; }
  int clientContentLength() { return (int)contentLength; }
  HTTPUpload &upload() { return up; }
  bool authenticate(const char *u, const char *p) { return user == u && password == p; }
  void requestAuthentication(HTTPAuthMethod, const char *, const String &) { send(401, "text/html", "login"); }
  void sendHeader(const char *, const char *) {}
  void send(int c, const char * = "", const String &b = "") { code = c; body = b.s; answers++; }

  // What a test sets up and reads back.
  typedef std::vector<std::pair<std::string, std::string>> Fields;
  std::vector<std::string> collected;
  std::map<std::string, std::string> headers;
  std::string host = "goallight.local", user, password, body;
  Fields fields;
  size_t contentLength = 0;
  HTTPUpload up;
  int code = 0, answers = 0;

  int request(HTTPMethod m, const char *path, Fields f = {}) {
    fields = f;
    answers = 0;
    routes.at({path, m}).handler();
    return code;
  }
  // Sends `file` in pieces the way the real server does. `abortAt`: the link drops there.
  int uploadFile(const char *path, const std::string &file, size_t abortAt = SIZE_MAX) {
    Route &r = routes.at({path, HTTP_POST});
    fields.clear();
    answers = 0;
    contentLength = file.size() + 200;
    up.status = UPLOAD_FILE_START;
    up.totalSize = up.currentSize = 0;
    r.upload();
    for (size_t i = 0; i < file.size(); i += up.currentSize) {
      if (i >= abortAt) {
        up.status = UPLOAD_FILE_ABORTED;
        r.upload();
        return 0;
      }
      up.status = UPLOAD_FILE_WRITE;
      up.currentSize = std::min(sizeof(up.buf), file.size() - i);
      memcpy(up.buf, file.data() + i, up.currentSize);
      r.upload();
      up.totalSize += up.currentSize;
    }
    up.status = UPLOAD_FILE_END;
    up.currentSize = 0;
    r.upload();
    r.handler();
    return code;
  }
};
