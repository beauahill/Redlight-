#pragma once
// Turns what someone typed as a light's name into one that works as a network
// address: "Beer Fridge!" -> "beer-fridge", reached at http://beer-fridge.local.
// Plain C++, so it also builds on a PC for tools/test_names.cpp.
#include <stddef.h>
#include <string.h>

static const size_t NAME_MAX_LEN = 24;

// `out` needs room for NAME_MAX_LEN + 1. Uses `fallback` when nothing usable is left.
static inline void cleanName(const char *in, char *out, const char *fallback) {
  size_t n = 0;
  for (; *in && n < NAME_MAX_LEN; in++) {
    char c = *in;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      out[n++] = c;
    } else if ((c == ' ' || c == '-' || c == '_' || c == '.') && n && out[n - 1] != '-') {
      out[n++] = '-';
    }
  }
  while (n && out[n - 1] == '-') n--;
  out[n] = 0;
  if (!n) strcpy(out, fallback);
}
