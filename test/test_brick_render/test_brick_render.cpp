#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "../../src/brick_fonts.h"
#include "../../src/brick_render.h"

static uint16_t frame[BRICK_PX * BRICK_PX];
static uint16_t band[BRICK_BAND_PIXELS];

void setUp(void) { memset(frame, 0, sizeof(frame)); }
void tearDown(void) {}

static uint16_t at(int x, int y) { return frame[y * BRICK_PX + x]; }

void test_cube_grid_lines_land_on_rounded_panel_pixels() {
  TEST_ASSERT_EQUAL(0, brickEdge(0));
  TEST_ASSERT_EQUAL(8, brickEdge(1));    // 7.5 rounds up
  TEST_ASSERT_EQUAL(15, brickEdge(2));
  TEST_ASSERT_EQUAL(240, brickEdge(32));
  TEST_ASSERT_EQUAL(480, brickEdge(64));
  TEST_ASSERT_EQUAL(-7, brickEdge(-1));  // the same half-up rounding off the panel
}

// Every panel pixel belongs to exactly one cube pixel, so adjacent fills
// neither gap nor overlap -- the cube's 2px border is 15 panel pixels.
void test_cube_pixels_tile_the_panel() {
  for (int y = 0; y < CUBE_FRAME_PX; ++y)
    for (int x = 0; x < CUBE_FRAME_PX; ++x)
      brickFillCubeRect(frame, x, y, 1, 1, (uint16_t)(y * CUBE_FRAME_PX + x + 1));
  for (int py = 0; py < BRICK_PX; ++py)
    for (int px = 0; px < BRICK_PX; ++px)
      TEST_ASSERT_NOT_EQUAL(0, at(px, py));
  TEST_ASSERT_EQUAL(1, at(7, 7));
  TEST_ASSERT_EQUAL(2, at(8, 0));
  TEST_ASSERT_EQUAL(64 * 64, at(479, 479));
  memset(frame, 0, sizeof(frame));
  brickFillCubeRect(frame, 0, 0, 64, 2, 0xF800);
  TEST_ASSERT_EQUAL(0xF800, at(100, 14));
  TEST_ASSERT_EQUAL(0, at(100, 15));
}

void test_fills_clip_to_the_panel() {
  brickFillRect(frame, -10, -10, 20, 20, 7);
  brickFillRect(frame, 470, 470, 50, 50, 9);
  TEST_ASSERT_EQUAL(7, at(0, 0));
  TEST_ASSERT_EQUAL(7, at(9, 9));
  TEST_ASSERT_EQUAL(0, at(10, 10));
  TEST_ASSERT_EQUAL(9, at(479, 479));
  brickFillCubeRect(frame, 10, 10, 0, 5, 3);  // empty
  TEST_ASSERT_EQUAL(0, at(80, 80));
}

// Each glyph's runs cover exactly its width on every row, so decoding never
// walks into the next glyph's data.
void test_every_glyph_row_spans_its_width() {
  const BrickFont* fonts[] = {&BRICK_FONT_LETTER, &BRICK_FONT_MONO_1,
                              &BRICK_FONT_MONO_2, &BRICK_FONT_MONO_4};
  for (const BrickFont* font : fonts) {
    for (int c = font->first; c <= font->last; ++c) {
      const BrickGlyph& g = font->glyphs[c - font->first];
      const uint8_t* runs = font->runs + g.runs_offset;
      for (int row = 0; row < g.height; ++row) {
        const uint8_t count = *runs++;
        int span = 0;
        for (int i = 0; i < count; ++i) span += *runs++;
        if (span > g.width) {
          char msg[48];
          snprintf(msg, sizeof(msg), "glyph 0x%02X row %d", c, row);
          TEST_FAIL_MESSAGE(msg);
        }
      }
      if (c < font->last) {
        TEST_ASSERT_EQUAL((uint32_t)(runs - font->runs),
                          font->glyphs[c - font->first + 1].runs_offset);
      }
    }
  }
}

// The fonts are the cube's at 7.5x: the letter font's 48px advance and the
// classic font's 6px cell become exact panel advances.
void test_fonts_advance_like_the_cube_fonts_scaled() {
  TEST_ASSERT_EQUAL(360, BRICK_FONT_LETTER.glyphs['A' - 0x20].x_advance);
  TEST_ASSERT_EQUAL(690, BRICK_FONT_LETTER.y_advance);
  TEST_ASSERT_EQUAL(45, BRICK_FONT_MONO_1.glyphs['A' - 0x20].x_advance);
  TEST_ASSERT_EQUAL(90, BRICK_FONT_MONO_2.glyphs['A' - 0x20].x_advance);
  TEST_ASSERT_EQUAL(180, BRICK_FONT_MONO_4.glyphs['A' - 0x20].x_advance);
}

// An 'I' drawn on a baseline has ink at its stem and none above its top.
void test_a_glyph_draws_above_its_baseline() {
  const BrickGlyph& g = BRICK_FONT_LETTER.glyphs['I' - 0x20];
  TEST_ASSERT_TRUE(brickDrawGlyph(frame, BRICK_FONT_LETTER, 'I', 60, 450, 0xFFFF));
  TEST_ASSERT_EQUAL(0xFFFF, at(60 + 360 / 2, 450 - g.height / 2));
  TEST_ASSERT_EQUAL(0, at(60 + 360 / 2, 450 + g.y_offset - 1));
  TEST_ASSERT_EQUAL(0, at(60 + 360 / 2, 451));
  TEST_ASSERT_FALSE(brickDrawGlyph(frame, BRICK_FONT_LETTER, 0x7F, 0, 0, 1));
}

// Adafruit_GFX's canvas mapping from an upright point to the panel, for
// `turns` quarter turns clockwise -- the reference brickGatherBand must match.
static void panelOf(int turns, int u, int v, int* x, int* y) {
  const int last = BRICK_PX - 1;
  switch (turns) {
    case 0: *x = u; *y = v; break;
    case 1: *x = last - v; *y = u; break;
    case 2: *x = last - u; *y = last - v; break;
    default: *x = v; *y = last - u; break;
  }
}

void test_gathered_bands_turn_the_frame_clockwise() {
  for (int i = 0; i < BRICK_PX * BRICK_PX; ++i) frame[i] = (uint16_t)(i * 2654435761u >> 16);
  static uint16_t panel[BRICK_PX * BRICK_PX];
  for (int turns = 0; turns < 4; ++turns) {
    for (int row = 0; row < BRICK_PX; row += BRICK_BAND_ROWS) {
      brickGatherBand(frame, (uint8_t)turns, row, band);
      memcpy(panel + row * BRICK_PX, band, sizeof(band));
    }
    for (int v = 0; v < BRICK_PX; v += 7) {
      for (int u = 0; u < BRICK_PX; u += 5) {
        int x, y;
        panelOf(turns, u, v, &x, &y);
        if (panel[y * BRICK_PX + x] != frame[v * BRICK_PX + u]) {
          char msg[64];
          snprintf(msg, sizeof(msg), "turns %d frame (%d,%d)", turns, u, v);
          TEST_FAIL_MESSAGE(msg);
        }
      }
    }
  }
}

// One quarter turn puts the frame's top edge on the panel's right edge.
void test_one_quarter_turn_puts_the_top_on_the_right() {
  brickFillRect(frame, 0, 0, BRICK_PX, 10, 0xF800);
  brickGatherBand(frame, 1, 0, band);
  TEST_ASSERT_EQUAL(0xF800, band[BRICK_PX - 1]);
  TEST_ASSERT_EQUAL(0, band[0]);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_cube_grid_lines_land_on_rounded_panel_pixels);
  RUN_TEST(test_cube_pixels_tile_the_panel);
  RUN_TEST(test_fills_clip_to_the_panel);
  RUN_TEST(test_every_glyph_row_spans_its_width);
  RUN_TEST(test_fonts_advance_like_the_cube_fonts_scaled);
  RUN_TEST(test_a_glyph_draws_above_its_baseline);
  RUN_TEST(test_gathered_bands_turn_the_frame_clockwise);
  RUN_TEST(test_one_quarter_turn_puts_the_top_on_the_right);
  return UNITY_END();
}
