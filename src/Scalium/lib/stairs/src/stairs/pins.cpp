#include "stairs/pins.h"

#include <cstdio>

namespace stairs {

#define STAIRS_PIN_ENTRY(pin) pin,
const uint8_t kLedPins[] = {STAIRS_LED_PINS(STAIRS_PIN_ENTRY)};
const uint8_t kSensorPins[] = {STAIRS_SENSOR_PINS(STAIRS_PIN_ENTRY)};
#undef STAIRS_PIN_ENTRY
const uint8_t kLedPinCount = sizeof(kLedPins);
const uint8_t kSensorPinCount = sizeof(kSensorPins);

const Setting kPinSettings[kPinSettingCount] = {Setting::PinLed, Setting::PinFirst, Setting::PinLast,
                                                Setting::PinUnder};

namespace {

const char* const kPinUse[kPinSettingCount] = {"the LED strip", "the sensor at the first step",
                                               "the sensor at the last step", "the sensor under the stairs"};

bool inList(const uint8_t* list, uint8_t count, int32_t pin) {
  for (uint8_t i = 0; i < count; ++i) {
    if (list[i] == pin) return true;
  }
  return false;
}

}  // namespace

bool ledPinAllowed(int32_t pin) { return inList(kLedPins, kLedPinCount, pin); }
bool sensorPinAllowed(int32_t pin) { return inList(kSensorPins, kSensorPinCount, pin); }
bool hasPullDown(int32_t pin) { return pin < 34; }

bool pinsUsable(const Settings& settings, char* reason, size_t size) {
  int32_t pin[kPinSettingCount];
  for (uint8_t i = 0; i < kPinSettingCount; ++i) pin[i] = settings.get(kPinSettings[i]);

  for (uint8_t i = 0; i < kPinSettingCount; ++i) {
    const bool allowed = i == 0 ? ledPinAllowed(pin[i]) : sensorPinAllowed(pin[i]);
    if (!allowed) {
      std::snprintf(reason, size, "GPIO %d cannot be used for %s.", int(pin[i]), kPinUse[i]);
      return false;
    }
  }
  for (uint8_t i = 0; i < kPinSettingCount; ++i) {
    for (uint8_t j = i + 1; j < kPinSettingCount; ++j) {
      if (pin[i] == pin[j]) {
        std::snprintf(reason, size, "GPIO %d cannot be used for both %s and %s.", int(pin[i]), kPinUse[i],
                      kPinUse[j]);
        return false;
      }
    }
  }
  return true;
}

bool repairPins(Settings& settings) {
  char reason[80];
  if (pinsUsable(settings, reason, sizeof reason)) return false;
  for (const Setting setting : kPinSettings) settings.set(setting, settingInfo(setting).initial);
  return true;
}

}  // namespace stairs
