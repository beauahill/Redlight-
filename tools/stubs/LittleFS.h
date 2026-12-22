#pragma once
#include "Arduino.h"
#include <map>
#include <memory>
// A file system in memory with a size limit.
struct FakeFS;
class File {
 public:
  std::shared_ptr<std::string> data;
  FakeFS *fs = nullptr;
  size_t pos = 0;
  explicit operator bool() const { return (bool)data; }
  size_t size() const { return data ? data->size() : 0; }
  size_t position() const { return pos; }
  int available() const { return (int)(size() - pos); }
  bool seek(uint32_t p) { if (p > size()) return false; pos = p; return true; }
  size_t read(uint8_t *b, size_t n) {
    n = std::min(n, size() - pos);
    memcpy(b, data->data() + pos, n);
    pos += n;
    return n;
  }
  size_t write(const uint8_t *b, size_t n);
  void close() { data.reset(); }
};
struct FakeFS {
  size_t total = 655360, overhead = 8192;
  size_t realLimit = 655360;   // a test lowers this to make the disk fill up early
  std::map<std::string, std::shared_ptr<std::string>> files;
  size_t totalBytes() { return total; }
  size_t usedBytes() { size_t n = overhead; for (auto &f : files) n += f.second->size(); return n; }
  bool exists(const char *p) { return files.count(p); }
  bool remove(const char *p) { return files.erase(p); }
  File open(const char *p, const char *mode) {
    File f;
    f.fs = this;
    if (*mode == 'w') files[p] = std::make_shared<std::string>();
    if (files.count(p)) f.data = files[p];
    return f;
  }
};
extern FakeFS LittleFS;
inline size_t File::write(const uint8_t *b, size_t n) {
  size_t used = fs->usedBytes(), room = fs->realLimit > used ? fs->realLimit - used : 0;
  n = std::min(n, room);
  data->append((const char *)b, n);
  return n;
}
