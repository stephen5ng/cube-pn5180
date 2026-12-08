#pragma once

#include <stdint.h>

// How a brick shows the cube's 64x64 frame on its 480x480 AMOLED: every frame
// pixel becomes a solid AMOLED_SCALE-square block, and the picture sits centred
// with a black margin. Whole-number scaling keeps the glyphs, borders and entry
// art pixel-for-pixel what a cube shows; 7 is the largest multiple of 64 that
// fits in 480.
#define CUBE_FRAME_PX 64
#define AMOLED_PANEL_PX 480
#define AMOLED_SCALE 7
#define AMOLED_FRAME_PX (CUBE_FRAME_PX * AMOLED_SCALE)
#define AMOLED_MARGIN_PX ((AMOLED_PANEL_PX - AMOLED_FRAME_PX) / 2)

// The frame goes out in bands of this many frame rows. Two, because the CO5300
// takes a window only when it starts on an even pixel and spans an even number
// of them (Waveshare's own LVGL demo rounds every flush to that), and one frame
// row is seven panel rows.
#define AMOLED_BAND_SRC_ROWS 2
#define AMOLED_BAND_PX_ROWS (AMOLED_BAND_SRC_ROWS * AMOLED_SCALE)
#define AMOLED_BAND_PIXELS (AMOLED_FRAME_PX * AMOLED_BAND_PX_ROWS)

static_assert(AMOLED_FRAME_PX <= AMOLED_PANEL_PX, "scaled frame must fit the panel");
static_assert(AMOLED_MARGIN_PX % 2 == 0, "CO5300 windows must start on an even pixel");
static_assert(AMOLED_FRAME_PX % 2 == 0, "CO5300 windows must be an even width");
static_assert(AMOLED_BAND_PX_ROWS % 2 == 0, "CO5300 windows must be an even height");
static_assert(CUBE_FRAME_PX % AMOLED_BAND_SRC_ROWS == 0, "bands must tile the frame");

// Panel row at which the band starting at frame row `first_row` is drawn.
inline int16_t amoledBandY(uint8_t first_row) {
  return AMOLED_MARGIN_PX + first_row * AMOLED_SCALE;
}

// Expands frame rows [first_row, first_row + AMOLED_BAND_SRC_ROWS) of a
// CUBE_FRAME_PX-wide RGB565 frame into `band`, AMOLED_BAND_PIXELS long, laid
// out row-major AMOLED_FRAME_PX wide.
inline void scaleCubeBand(const uint16_t* frame, uint8_t first_row, uint16_t* band) {
  for (uint8_t r = 0; r < AMOLED_BAND_SRC_ROWS; ++r) {
    const uint16_t* src = frame + (first_row + r) * CUBE_FRAME_PX;
    uint16_t* first_line = band + r * AMOLED_SCALE * AMOLED_FRAME_PX;
    uint16_t* out = first_line;
    for (uint8_t x = 0; x < CUBE_FRAME_PX; ++x) {
      for (uint8_t k = 0; k < AMOLED_SCALE; ++k) *out++ = src[x];
    }
    for (uint8_t k = 1; k < AMOLED_SCALE; ++k) {
      uint16_t* line = first_line + k * AMOLED_FRAME_PX;
      for (uint16_t i = 0; i < AMOLED_FRAME_PX; ++i) line[i] = first_line[i];
    }
  }
}
