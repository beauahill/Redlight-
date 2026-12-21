#pragma once
// IMA ADPCM as stored in WAV files (format tag 0x11): 4 bits per sample, a
// quarter the size of 16-bit PCM. Plain C++, so it also builds on a PC for
// tools/test_adpcm.cpp.
#include <stddef.h>
#include <stdint.h>

static const int8_t IMA_INDEX_STEP[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static const int16_t IMA_STEP[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,   253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,   876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

struct ImaState {
  int32_t sample;
  int32_t index;
};

static inline ImaState imaBlockStart(const uint8_t *head) {
  ImaState s = {(int16_t)(head[0] | (head[1] << 8)), head[2] > 88 ? 88 : head[2]};
  return s;
}

// One 4-bit code to the next sample. Same arithmetic as ffmpeg, which is what
// tools/make_horn.sh encodes with, so the decoder tracks the encoder exactly.
static inline int16_t imaNext(ImaState &s, uint8_t code) {
  int32_t diff = ((2 * (code & 7) + 1) * IMA_STEP[s.index]) >> 3;
  s.sample += (code & 8) ? -diff : diff;
  if (s.sample > 32767) s.sample = 32767;
  if (s.sample < -32768) s.sample = -32768;
  s.index += IMA_INDEX_STEP[code & 7];
  if (s.index < 0) s.index = 0;
  if (s.index > 88) s.index = 88;
  return (int16_t)s.sample;
}

// The most samples (per channel) a block of this many bytes can hold.
static inline size_t imaSamplesPerBlock(size_t blockBytes, int channels) {
  size_t head = 4 * (size_t)channels;
  return blockBytes < head ? 0 : 1 + (blockBytes - head) * 2 / channels;
}

// Decodes one block to mono samples; stereo is mixed down. `out` needs room
// for imaSamplesPerBlock(). Returns how many samples were written.
static inline size_t imaDecodeBlock(const uint8_t *in, size_t len, int channels, int16_t *out) {
  size_t n = 0;
  if (channels == 1) {
    if (len < 4) return 0;
    ImaState s = imaBlockStart(in);
    out[n++] = (int16_t)s.sample;
    for (size_t i = 4; i < len; i++) {
      out[n++] = imaNext(s, in[i] & 15);
      out[n++] = imaNext(s, in[i] >> 4);
    }
    return n;
  }
  if (len < 8) return 0;
  ImaState l = imaBlockStart(in), r = imaBlockStart(in + 4);
  out[n++] = (int16_t)((l.sample + r.sample) / 2);
  // Then 4 bytes (8 samples) of left, 4 bytes of right, and so on.
  for (size_t i = 8; i + 8 <= len; i += 8) {
    int16_t left[8];
    for (int k = 0; k < 4; k++) {
      left[2 * k] = imaNext(l, in[i + k] & 15);
      left[2 * k + 1] = imaNext(l, in[i + k] >> 4);
    }
    for (int k = 0; k < 4; k++) {
      int32_t a = imaNext(r, in[i + 4 + k] & 15);
      int32_t b = imaNext(r, in[i + 4 + k] >> 4);
      out[n++] = (int16_t)((left[2 * k] + a) / 2);
      out[n++] = (int16_t)((left[2 * k + 1] + b) / 2);
    }
  }
  return n;
}
