// PC test for src/adpcm.h: decodes an IMA ADPCM WAV and compares every sample
// with ffmpeg's own decode of the same file.
//
//   ffmpeg -i in.mp3 -ac 1 -ar 22050 -c:a adpcm_ima_wav a.wav
//   ffmpeg -i a.wav -f s16le -c:a pcm_s16le a.raw
//   g++ -std=c++17 -I src tools/test_adpcm.cpp -o /tmp/test_adpcm
//   /tmp/test_adpcm a.wav a.raw        (repeat the pair for more files)
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include "adpcm.h"

static std::vector<uint8_t> load(const char *name) {
  std::ifstream f(name, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
static uint32_t le(const uint8_t *p, int n) {
  uint32_t v = 0;
  for (int i = 0; i < n; i++) v |= (uint32_t)p[i] << (8 * i);
  return v;
}

static bool check(const char *wavName, const char *rawName) {
  std::vector<uint8_t> wav = load(wavName), raw = load(rawName);
  if (wav.size() < 12 || memcmp(&wav[0], "RIFF", 4) || memcmp(&wav[8], "WAVE", 4)) {
    printf("%s: not a WAV file\n", wavName);
    return false;
  }
  unsigned format = 0, channels = 0, rate = 0, block = 0;
  size_t data = 0, dataLen = 0;
  for (size_t p = 12; p + 8 <= wav.size();) {
    uint32_t len = le(&wav[p + 4], 4);
    if (!memcmp(&wav[p], "fmt ", 4)) {
      format = le(&wav[p + 8], 2);
      channels = le(&wav[p + 10], 2);
      rate = le(&wav[p + 12], 4);
      block = le(&wav[p + 20], 2);
    } else if (!memcmp(&wav[p], "data", 4)) {
      data = p + 8;
      dataLen = len < wav.size() - data ? len : wav.size() - data;
      break;
    }
    p += 8 + len + (len & 1);
  }
  if (format != 0x11 || channels < 1 || channels > 2 || !block || !dataLen) {
    printf("%s: not an IMA ADPCM WAV (format %u)\n", wavName, format);
    return false;
  }
  std::vector<int16_t> mine, out(imaSamplesPerBlock(block, channels));
  for (size_t p = 0; p < dataLen; p += block) {
    size_t n = imaDecodeBlock(&wav[data + p], dataLen - p < block ? dataLen - p : block, channels, out.data());
    mine.insert(mine.end(), out.begin(), out.begin() + n);
  }
  // ffmpeg's decode, mixed down the same way for stereo.
  std::vector<int16_t> theirs;
  for (size_t i = 0; i + 2 * channels <= raw.size(); i += 2 * channels) {
    int32_t sum = 0;
    for (unsigned c = 0; c < channels; c++) sum += (int16_t)le(&raw[i + 2 * c], 2);
    theirs.push_back((int16_t)(sum / (int)channels));
  }
  size_t n = mine.size() < theirs.size() ? mine.size() : theirs.size(), bad = 0;
  for (size_t i = 0; i < n; i++) bad += mine[i] != theirs[i];
  bool ok = n > 0 && bad == 0 && mine.size() >= theirs.size() && mine.size() - theirs.size() < out.size();
  printf("%s: %u Hz, %u ch, block %u: %zu samples decoded, ffmpeg has %zu, %zu differ: %s\n", wavName, rate,
         channels, block, mine.size(), theirs.size(), bad, ok ? "ok" : "FAIL");
  return ok;
}

int main(int argc, char **argv) {
  if (argc < 3 || argc % 2 == 0) {
    printf("usage: %s file.wav file.raw [more pairs]\n", argv[0]);
    return 2;
  }
  bool ok = true;
  for (int i = 1; i + 1 < argc; i += 2) ok = check(argv[i], argv[i + 1]) && ok;
  printf(ok ? "all passed\n" : "FAILED\n");
  return ok ? 0 : 1;
}
