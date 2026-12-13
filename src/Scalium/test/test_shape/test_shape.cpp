// The number of steps and of LEDs per step, chosen on the page, and the limit on the LEDs
// they add up to.

#include <unity.h>

#include "stairs/engine.h"
#include "stairs/shape.h"

using namespace stairs;

namespace {

bool usable(const Settings& settings, const char* expectedReason = nullptr) {
  char reason[100] = "";
  const bool ok = shapeUsable(settings, reason, sizeof reason);
  if (expectedReason != nullptr) TEST_ASSERT_EQUAL_STRING(expectedReason, reason);
  return ok;
}

Settings shape(int32_t steps, int32_t ledsPerStep) {
  Settings settings;
  settings.set(Setting::Steps, steps);
  settings.set(Setting::LedsPerStep, ledsPerStep);
  return settings;
}

}  // namespace

void test_the_default_staircase_is_14_steps_of_36_leds() {
  Settings settings;
  TEST_ASSERT_EQUAL(14, settings.get(Setting::Steps));
  TEST_ASSERT_EQUAL(36, settings.get(Setting::LedsPerStep));
  TEST_ASSERT_TRUE(usable(settings));
  TEST_ASSERT_FALSE(repairShape(settings));

  const Layout layout = layoutOf(settings);
  TEST_ASSERT_EQUAL(14, layout.steps);
  TEST_ASSERT_EQUAL(504, layout.leds);
  TEST_ASSERT_EQUAL(36 * 13, layout.first[13]);
  TEST_ASSERT_EQUAL(36, layout.count[13]);
}

void test_the_steps_stay_within_what_the_engine_can_hold() {
  TEST_ASSERT_EQUAL(1, shape(0, 36).get(Setting::Steps));
  TEST_ASSERT_EQUAL(kMaxSteps, shape(100, 10).get(Setting::Steps));
  TEST_ASSERT_EQUAL(1, shape(14, 0).get(Setting::LedsPerStep));
}

void test_up_to_the_most_leds_is_usable() {
  TEST_ASSERT_TRUE(usable(shape(20, 50)));  // exactly kMaxLeds
  TEST_ASSERT_TRUE(usable(shape(1, 300)));
  TEST_ASSERT_TRUE(usable(shape(32, 31)));
}

void test_too_many_leds_are_refused() {
  TEST_ASSERT_FALSE(usable(shape(32, 32), "Too many LEDs: 32 x 32 = 1024, at most 1000."));
  TEST_ASSERT_FALSE(usable(shape(4, 300)));
}

void test_too_many_stored_leds_go_back_to_the_default_staircase() {
  Settings settings = shape(32, 300);
  TEST_ASSERT_TRUE(repairShape(settings));
  TEST_ASSERT_EQUAL(14, settings.get(Setting::Steps));
  TEST_ASSERT_EQUAL(36, settings.get(Setting::LedsPerStep));
  TEST_ASSERT_TRUE(usable(settings));
}

void test_a_change_of_either_is_a_new_staircase() {
  const Settings standard;
  TEST_ASSERT_FALSE(shapeDiffers(standard, standard));
  TEST_ASSERT_TRUE(shapeDiffers(standard, shape(15, 36)));
  TEST_ASSERT_TRUE(shapeDiffers(standard, shape(14, 30)));
  Settings brighter;
  brighter.set(Setting::Brightness, 50);
  TEST_ASSERT_FALSE(shapeDiffers(standard, brighter));
}

void test_the_engine_reports_the_staircase_it_was_built_for() {
  EngineConfig config;
  config.layout = layoutOf(shape(20, 50));
  const Engine engine(config);
  const EngineState state = engine.state(0);
  TEST_ASSERT_EQUAL(20, state.steps);
  TEST_ASSERT_EQUAL(1000, state.leds);
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_default_staircase_is_14_steps_of_36_leds);
  RUN_TEST(test_the_steps_stay_within_what_the_engine_can_hold);
  RUN_TEST(test_up_to_the_most_leds_is_usable);
  RUN_TEST(test_too_many_leds_are_refused);
  RUN_TEST(test_too_many_stored_leds_go_back_to_the_default_staircase);
  RUN_TEST(test_a_change_of_either_is_a_new_staircase);
  RUN_TEST(test_the_engine_reports_the_staircase_it_was_built_for);
  return UNITY_END();
}
