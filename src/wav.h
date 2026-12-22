#pragma once
// Reads the header of a WAV file. `F` is anything with read(buf, n),
// position(), size() and seek(pos), so it also builds on a PC for the tests.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct Wav {
  uint16_t format = 0, channels = 0, bits = 0, blockBytes = 0;
  uint32_t rate = 0, dataLen = 0;
  bool adpcm() const { return format == 0x11; }
};

// Leaves `f` at its first sample. Returns why the light cannot play the file,
// or nullptr when it can.
template <class F>
const char *readWavHeader(F &f, Wav &w) {
  uint8_t b[16];
  if (f.read(b, 12) != 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) return "it is not a WAV file";

  while (f.read(b, 8) == 8) {
    uint32_t len = b[4] | (b[5] << 8) | (b[6] << 16) | ((uint32_t)b[7] << 24);
    if (!memcmp(b, "data", 4)) {
      w.dataLen = len;
      break;
    }
    bool isFormat = !memcmp(b, "fmt ", 4) && len >= 16;
    uint64_t next = (uint64_t)f.position() + len + (len & 1);
    if (isFormat) {
      if (f.read(b, 16) != 16) break;
      w.format = b[0] | (b[1] << 8);
      w.channels = b[2] | (b[3] << 8);
      w.rate = b[4] | (b[5] << 8) | (b[6] << 16) | ((uint32_t)b[7] << 24);
      w.blockBytes = b[12] | (b[13] << 8);
      w.bits = b[14] | (b[15] << 8);
    }
    if (next > f.size() || !f.seek((uint32_t)next)) break;   // the file ends inside this part
  }

  if (w.channels < 1 || w.channels > 2 || !w.rate) return "its sound format can't be read (mono or stereo only)";
  if (w.adpcm()) {
    if (w.bits != 4 || w.blockBytes < 4 * w.channels || w.blockBytes > 4096) return "its ADPCM blocks are an odd size";
  } else if (w.format != 1 || w.bits != 16) {
    return "it is not 16-bit PCM or IMA ADPCM";
  }
  if (!w.dataLen || f.position() >= f.size()) return "there is no sound in it";
  return nullptr;
}
