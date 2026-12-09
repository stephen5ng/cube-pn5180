#pragma once

#include <stddef.h>
#include <stdint.h>

// How a brick draws the cube's picture at its AMOLED's own resolution. The
// cube's display code lays everything out on a 64x64 grid; the brick keeps
// that layout and draws it on a BRICK_PX square, 7.5 panel pixels to the cube
// pixel, with rectangles landing on exact panel edges and text redrawn from
// native-size fonts (brick_fonts.h). No Arduino dependencies, so it tests
// natively.
//
// The frame is drawn upright into a BRICK_PX x BRICK_PX RGB565 buffer and
// turned only when it is copied out to the panel (brickGatherBand).

#define CUBE_FRAME_PX 64
#define BRICK_PX 480

// Rows per transfer to the panel. Even, because the CO5300 takes a window only
// when it starts on an even pixel and spans an even count (Waveshare's own LVGL
// demo rounds every flush to that).
#define BRICK_BAND_ROWS 16
#define BRICK_BAND_PIXELS (BRICK_PX * BRICK_BAND_ROWS)

static_assert(BRICK_PX % BRICK_BAND_ROWS == 0, "bands must tile the panel");
static_assert(BRICK_BAND_ROWS % 2 == 0, "CO5300 windows must be an even height");

// The panel coordinate of cube-grid line `logical`: round(logical * 7.5).
// Adjacent cube pixels share an edge, so a filled area has no gaps or overlaps
// whatever its position.
inline int32_t brickEdge(int32_t logical) {
  const int32_t twice = logical * 15 + 1;  // 2 * (7.5 * logical + 0.5)
  return twice >= 0 ? twice / 2 : -((-twice + 1) / 2);
}

inline void brickFillRect(uint16_t* frame, int32_t x, int32_t y, int32_t w,
                          int32_t h, uint16_t color) {
  int32_t x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
  int32_t x1 = x + w > BRICK_PX ? BRICK_PX : x + w;
  int32_t y1 = y + h > BRICK_PX ? BRICK_PX : y + h;
  for (int32_t row = y0; row < y1; ++row) {
    uint16_t* line = frame + row * BRICK_PX;
    for (int32_t col = x0; col < x1; ++col) line[col] = color;
  }
}

// Fills the panel area of cube pixels [x, x+w) x [y, y+h).
inline void brickFillCubeRect(uint16_t* frame, int32_t x, int32_t y, int32_t w,
                              int32_t h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  const int32_t x0 = brickEdge(x), y0 = brickEdge(y);
  brickFillRect(frame, x0, y0, brickEdge(x + w) - x0, brickEdge(y + h) - y0, color);
}

// One glyph of a native font. Offsets are from the pen position on the
// baseline, as in Adafruit_GFX's GFXglyph, but wide enough for 400px glyphs.
struct BrickGlyph {
  uint32_t runs_offset;
  uint16_t width;
  uint16_t height;
  int16_t x_offset;
  int16_t y_offset;
  uint16_t x_advance;
};

// Glyph rows are run lengths: per row, a count byte and then that many bytes
// alternating blank and ink, blank first.
struct BrickFont {
  const uint8_t* runs;
  const BrickGlyph* glyphs;
  uint8_t first;
  uint8_t last;
  uint16_t y_advance;
};

inline bool brickFontHas(const BrickFont& font, uint8_t c) {
  return c >= font.first && c <= font.last;
}

// Draws glyph `c` with its pen at (pen_x, baseline_y), ink only. False when
// the font has no such glyph.
inline bool brickDrawGlyph(uint16_t* frame, const BrickFont& font, uint8_t c,
                           int32_t pen_x, int32_t baseline_y, uint16_t color) {
  if (!brickFontHas(font, c)) return false;
  const BrickGlyph& glyph = font.glyphs[c - font.first];
  const uint8_t* runs = font.runs + glyph.runs_offset;
  const int32_t left = pen_x + glyph.x_offset;
  const int32_t top = baseline_y + glyph.y_offset;
  for (uint16_t row = 0; row < glyph.height; ++row) {
    const uint8_t count = *runs++;
    int32_t x = left;
    for (uint8_t i = 0; i < count; ++i) {
      const uint8_t length = *runs++;
      if (i % 2 == 1) brickFillRect(frame, x, top + row, length, 1, color);
      x += length;
    }
  }
  return true;
}

// Copies panel rows [first_row, first_row + BRICK_BAND_ROWS) into `band`, for
// an upright frame turned `quarter_turns` quarter turns clockwise. With one
// turn, the frame's top edge runs down the panel's right edge -- the same
// mapping as Adafruit_GFX's setRotation(1). Each loop walks the frame along a
// row, which is what keeps a frame held in PSRAM fast to read.
inline void brickGatherBand(const uint16_t* frame, uint8_t quarter_turns,
                            int32_t first_row, uint16_t* band) {
  const int32_t last = BRICK_PX - 1;
  switch (quarter_turns & 3) {
    case 0:
      for (int32_t r = 0; r < BRICK_BAND_ROWS; ++r) {
        const uint16_t* src = frame + (first_row + r) * BRICK_PX;
        uint16_t* dst = band + r * BRICK_PX;
        for (int32_t x = 0; x < BRICK_PX; ++x) dst[x] = src[x];
      }
      break;
    case 1:  // panel (x, y) shows frame (y, last - x)
      for (int32_t x = 0; x < BRICK_PX; ++x) {
        const uint16_t* src = frame + (last - x) * BRICK_PX + first_row;
        for (int32_t r = 0; r < BRICK_BAND_ROWS; ++r) band[r * BRICK_PX + x] = src[r];
      }
      break;
    case 2:  // panel (x, y) shows frame (last - x, last - y)
      for (int32_t r = 0; r < BRICK_BAND_ROWS; ++r) {
        const uint16_t* src = frame + (last - (first_row + r)) * BRICK_PX;
        uint16_t* dst = band + r * BRICK_PX;
        for (int32_t x = 0; x < BRICK_PX; ++x) dst[x] = src[last - x];
      }
      break;
    case 3:  // panel (x, y) shows frame (last - y, x)
      for (int32_t x = 0; x < BRICK_PX; ++x) {
        const uint16_t* src = frame + x * BRICK_PX + (last - first_row);
        for (int32_t r = 0; r < BRICK_BAND_ROWS; ++r) band[r * BRICK_PX + x] = *(src - r);
      }
      break;
  }
}
