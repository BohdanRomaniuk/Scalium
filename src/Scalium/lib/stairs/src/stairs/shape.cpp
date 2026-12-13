#include "stairs/shape.h"

#include <cstdio>

namespace stairs {

namespace {

#define X(name, key, lowest, highest, initial) constexpr int32_t kHighest##name = highest;
STAIRS_SETTINGS(X)
#undef X
static_assert(kHighestSteps == kMaxSteps, "the range of Setting::Steps in settings.h must end at kMaxSteps");
static_assert(kHighestLedsPerStep <= kMaxLeds, "the range of Setting::LedsPerStep in settings.h is too wide");

int32_t ledCount(const Settings& settings) {
  return settings.get(Setting::Steps) * settings.get(Setting::LedsPerStep);
}

}  // namespace

Layout layoutOf(const Settings& settings) {
  return Layout::uniform(uint8_t(settings.get(Setting::Steps)), uint16_t(settings.get(Setting::LedsPerStep)));
}

bool shapeUsable(const Settings& settings, char* reason, size_t size) {
  const int32_t leds = ledCount(settings);
  if (leds <= kMaxLeds) return true;
  std::snprintf(reason, size, "Too many LEDs: %d x %d = %d, at most %d.", int(settings.get(Setting::Steps)),
                int(settings.get(Setting::LedsPerStep)), int(leds), int(kMaxLeds));
  return false;
}

bool repairShape(Settings& settings) {
  if (ledCount(settings) <= kMaxLeds) return false;
  settings.set(Setting::Steps, settingInfo(Setting::Steps).initial);
  settings.set(Setting::LedsPerStep, settingInfo(Setting::LedsPerStep).initial);
  return true;
}

bool shapeDiffers(const Settings& a, const Settings& b) {
  return a.get(Setting::Steps) != b.get(Setting::Steps) || a.get(Setting::LedsPerStep) != b.get(Setting::LedsPerStep);
}

}  // namespace stairs
