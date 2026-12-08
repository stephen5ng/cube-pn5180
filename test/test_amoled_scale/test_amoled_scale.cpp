#include <stdio.h>
#include <unity.h>
#include "../../src/amoled_scale.h"

static uint16_t frame[CUBE_FRAME_PX * CUBE_FRAME_PX];
static uint16_t band[AMOLED_BAND_PIXELS];

static uint16_t pixelValue(int x, int y) { return (uint16_t)(y * CUBE_FRAME_PX + x + 1); }

void setUp(void) {
  for (int y = 0; y < CUBE_FRAME_PX; ++y)
    for (int x = 0; x < CUBE_FRAME_PX; ++x) frame[y * CUBE_FRAME_PX + x] = pixelValue(x, y);
}
void tearDown(void) {}

void test_geometry_centres_a_448_square() {
  TEST_ASSERT_EQUAL(448, AMOLED_FRAME_PX);
  TEST_ASSERT_EQUAL(16, AMOLED_MARGIN_PX);
  TEST_ASSERT_EQUAL(AMOLED_PANEL_PX, AMOLED_FRAME_PX + 2 * AMOLED_MARGIN_PX);
}

void test_bands_tile_the_frame_on_even_rows() {
  for (uint8_t row = 0; row < CUBE_FRAME_PX; row += AMOLED_BAND_SRC_ROWS) {
    TEST_ASSERT_EQUAL(0, amoledBandY(row) % 2);
  }
  TEST_ASSERT_EQUAL(16, amoledBandY(0));
  TEST_ASSERT_EQUAL(AMOLED_MARGIN_PX + AMOLED_FRAME_PX,
                    amoledBandY(CUBE_FRAME_PX - AMOLED_BAND_SRC_ROWS) + AMOLED_BAND_PX_ROWS);
}

// Every panel pixel in the band shows the frame pixel whose block it lies in.
void test_each_frame_pixel_becomes_a_solid_block() {
  for (uint8_t first = 0; first < CUBE_FRAME_PX; first += AMOLED_BAND_SRC_ROWS) {
    scaleCubeBand(frame, first, band);
    for (int py = 0; py < AMOLED_BAND_PX_ROWS; ++py) {
      for (int px = 0; px < AMOLED_FRAME_PX; ++px) {
        const uint16_t want = pixelValue(px / AMOLED_SCALE, first + py / AMOLED_SCALE);
        if (band[py * AMOLED_FRAME_PX + px] != want) {
          char msg[64];
          snprintf(msg, sizeof(msg), "band %d panel (%d,%d)", first, px, py);
          TEST_FAIL_MESSAGE(msg);
        }
      }
    }
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_geometry_centres_a_448_square);
  RUN_TEST(test_bands_tile_the_frame_on_even_rows);
  RUN_TEST(test_each_frame_pixel_becomes_a_solid_block);
  return UNITY_END();
}
