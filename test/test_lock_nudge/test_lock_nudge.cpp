#include <unity.h>
#include "lock_nudge.h"

void setUp() {}
void tearDown() {}

void test_whole_pixel_pulse_repeats() {
  const unsigned long times[] = {0, 111, 112, 222, 223, 333, 444, 445, 555, 556, 666};
  const uint8_t rows[] = {0, 0, 1, 1, 2, 2, 2, 1, 1, 0, 0};
  for (unsigned i = 0; i < sizeof(rows); ++i) {
    TEST_ASSERT_EQUAL_UINT8(rows[i], lockNudgeOffset(times[i]));
    TEST_ASSERT_EQUAL_UINT8(rows[i], lockNudgeOffset(times[i] + 667));
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_whole_pixel_pulse_repeats);
  return UNITY_END();
}
