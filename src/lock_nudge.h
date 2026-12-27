#pragma once
#include <stdint.h>

// Integer row transitions of a two-pixel sine-squared pulse.
inline uint8_t lockNudgeOffset(unsigned long elapsed_ms) {
  constexpr unsigned long period_ms = 667;
  const auto phase = elapsed_ms % period_ms;
  const auto edge = phase < period_ms - phase ? phase : period_ms - phase;
  return edge < 112 ? 0 : edge < 223 ? 1 : 2;
}
