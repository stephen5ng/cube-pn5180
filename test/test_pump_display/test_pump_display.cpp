#include <unity.h>
#include "../../src/pump_display.h"

void setUp() {}
void tearDown() {}

void test_fill_and_flash() {
  TEST_ASSERT_EQUAL_INT(64, parsePumpHeight("64"));
  TEST_ASSERT_EQUAL_INT(0, parsePumpHeight("0"));
  TEST_ASSERT_EQUAL_INT(-1, parsePumpHeight("65"));
  TEST_ASSERT_EQUAL_INT(-1, parsePumpHeight("1x"));
  TEST_ASSERT_EQUAL_INT(-1, parsePumpHeight(""));
  TEST_ASSERT_EQUAL_UINT8(255, pumpFlashStrength(200));
  TEST_ASSERT_EQUAL_UINT8(127, pumpFlashStrength(285));
  TEST_ASSERT_EQUAL_UINT8(0, pumpFlashStrength(370));
  TEST_ASSERT_EQUAL_HEX16(0xffff, pumpMix565(0xdd28, 0xffff, 255));
  TEST_ASSERT_EQUAL_HEX16(0xdd28, pumpMix565(0xdd28, 0xffff, 0));
}
int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fill_and_flash);
  return UNITY_END();
}
