// The pins offered on the page for the LED strip and the sensors, and the check that the
// four chosen pins can work together.

#include <unity.h>

#include <initializer_list>

#include "stairs/pins.h"

using namespace stairs;

namespace {

bool usable(const Settings& settings, const char* expectedReason = nullptr) {
  char reason[100] = "";
  const bool ok = pinsUsable(settings, reason, sizeof reason);
  if (expectedReason != nullptr) TEST_ASSERT_EQUAL_STRING(expectedReason, reason);
  return ok;
}

}  // namespace

void test_the_default_wiring_is_usable() {
  Settings settings;
  TEST_ASSERT_EQUAL(16, settings.get(Setting::PinLed));
  TEST_ASSERT_EQUAL(19, settings.get(Setting::PinFirst));
  TEST_ASSERT_EQUAL(17, settings.get(Setting::PinLast));
  TEST_ASSERT_EQUAL(21, settings.get(Setting::PinUnder));
  TEST_ASSERT_TRUE(usable(settings));
  TEST_ASSERT_FALSE(repairPins(settings));
}

void test_pins_the_board_needs_are_never_offered() {
  // Boot button, USB serial, blue LED, flash memory, flash voltage.
  for (int32_t pin : {0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12}) {
    TEST_ASSERT_FALSE(ledPinAllowed(pin));
    TEST_ASSERT_FALSE(sensorPinAllowed(pin));
  }
  // Pins that do not exist on the chip.
  for (int32_t pin : {-1, 20, 24, 28, 29, 30, 31, 37, 38, 40}) TEST_ASSERT_FALSE(sensorPinAllowed(pin));
}

void test_read_only_pins_are_for_sensors_only() {
  for (int32_t pin : {34, 35, 36, 39}) {
    TEST_ASSERT_FALSE(ledPinAllowed(pin));
    TEST_ASSERT_TRUE(sensorPinAllowed(pin));
    TEST_ASSERT_FALSE(hasPullDown(pin));
  }
  TEST_ASSERT_TRUE(hasPullDown(19));
  // Every LED pin can take a sensor as well.
  for (uint8_t i = 0; i < kLedPinCount; ++i) TEST_ASSERT_TRUE(sensorPinAllowed(kLedPins[i]));
  TEST_ASSERT_EQUAL(kLedPinCount + 4, kSensorPinCount);
}

void test_a_pin_cannot_do_two_jobs() {
  Settings settings;
  settings.set(Setting::PinFirst, 17);
  TEST_ASSERT_FALSE(usable(settings, "GPIO 17 cannot be used for both the sensor at the first step and the sensor at the last step."));
  settings.set(Setting::PinFirst, 16);
  TEST_ASSERT_FALSE(usable(settings, "GPIO 16 cannot be used for both the LED strip and the sensor at the first step."));
  settings.set(Setting::PinFirst, 19);
  settings.set(Setting::PinUnder, 19);
  TEST_ASSERT_FALSE(usable(settings, "GPIO 19 cannot be used for both the sensor at the first step and the sensor under the stairs."));
}

void test_a_pin_must_suit_its_job() {
  Settings settings;
  settings.set(Setting::PinLed, 34);
  TEST_ASSERT_FALSE(usable(settings, "GPIO 34 cannot be used for the LED strip."));
  settings.set(Setting::PinLed, 16);
  settings.set(Setting::PinLast, 12);
  TEST_ASSERT_FALSE(usable(settings, "GPIO 12 cannot be used for the sensor at the last step."));
  settings.set(Setting::PinLast, 34);
  TEST_ASSERT_TRUE(usable(settings));
}

void test_the_wiring_can_be_moved() {
  Settings settings;
  settings.set(Setting::PinLed, 4);
  settings.set(Setting::PinFirst, 16);
  settings.set(Setting::PinLast, 39);
  settings.set(Setting::PinUnder, 33);
  TEST_ASSERT_TRUE(usable(settings));
  TEST_ASSERT_FALSE(repairPins(settings));
  TEST_ASSERT_EQUAL(4, settings.get(Setting::PinLed));
}

void test_unusable_stored_pins_go_back_to_the_defaults() {
  Settings settings;
  settings.set(Setting::PinLed, 4);
  settings.set(Setting::PinFirst, 4);
  settings.set(Setting::PinLast, 22);
  TEST_ASSERT_TRUE(repairPins(settings));
  TEST_ASSERT_EQUAL(16, settings.get(Setting::PinLed));
  TEST_ASSERT_EQUAL(19, settings.get(Setting::PinFirst));
  TEST_ASSERT_EQUAL(17, settings.get(Setting::PinLast));
  TEST_ASSERT_EQUAL(21, settings.get(Setting::PinUnder));
  TEST_ASSERT_TRUE(usable(settings));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_default_wiring_is_usable);
  RUN_TEST(test_pins_the_board_needs_are_never_offered);
  RUN_TEST(test_read_only_pins_are_for_sensors_only);
  RUN_TEST(test_a_pin_cannot_do_two_jobs);
  RUN_TEST(test_a_pin_must_suit_its_job);
  RUN_TEST(test_the_wiring_can_be_moved);
  RUN_TEST(test_unusable_stored_pins_go_back_to_the_defaults);
  return UNITY_END();
}
