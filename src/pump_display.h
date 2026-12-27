#pragma once
#include <stdint.h>

// A retained height is measured in sixty-fourths of the glyph's ink height.
inline int parsePumpHeight(const char* text) {
  if (!text || !*text) return -1;
  int rows = 0;
  for (; *text; ++text) {
    if (*text < '0' || *text > '9') return -1;
    rows = rows * 10 + (*text - '0');
    if (rows > 64) return -1;
  }
  return rows;
}

inline uint8_t pumpFlashStrength(unsigned long elapsed) {
  if (elapsed <= 200) return 255;
  if (elapsed >= 370) return 0;
  return (370 - elapsed) * 255 / 170;
}

inline uint16_t pumpMix565(uint16_t from, uint16_t to, uint8_t amount) {
  const int keep = 255 - amount;
  const int r = ((from >> 11) * keep + (to >> 11) * amount) / 255;
  const int g = (((from >> 5) & 63) * keep + ((to >> 5) & 63) * amount) / 255;
  const int b = ((from & 31) * keep + (to & 31) * amount) / 255;
  return (r << 11) | (g << 5) | b;
}
