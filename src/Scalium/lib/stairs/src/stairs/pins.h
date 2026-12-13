#pragma once

#include <cstddef>
#include <cstdint>

#include "stairs/settings.h"

// Which pins of a classic ESP32 may be chosen on the page for the LED strip and the motion
// sensors, and the check that the four chosen pins can work together.
//
// Left out on purpose:
//   0, 2        the BOOT button and the blue LED (config.h); 0 and 2 also decide at power-up
//               whether the chip starts or waits for new firmware
//   1, 3        the USB cable (serial port)
//   6 to 11     the flash memory the firmware is stored in
//   12          a HIGH level at power-up makes the chip choose the wrong flash voltage and
//               not start; a sensor that sees someone at that moment would do exactly that
//   34 to 39    (LED strip only) they can only read, not send
namespace stairs {

// The pins, as a list each: STAIRS_LED_PINS(X) calls X(pin) for every pin. The firmware
// builds its FastLED set-up from the same list, see src/led_output.cpp.
#define STAIRS_LED_PINS(X) \
  X(4) X(5) X(13) X(14) X(15) X(16) X(17) X(18) X(19) X(21) X(22) X(23) X(25) X(26) X(27) X(32) X(33)
// Pins 34 to 39 have no pull-down inside the chip: a sensor on one of them must stay
// connected, a loose wire there reads as anything.
#define STAIRS_SENSOR_PINS(X) STAIRS_LED_PINS(X) X(34) X(35) X(36) X(39)

extern const uint8_t kLedPins[];
extern const uint8_t kLedPinCount;
extern const uint8_t kSensorPins[];
extern const uint8_t kSensorPinCount;

bool ledPinAllowed(int32_t pin);
bool sensorPinAllowed(int32_t pin);
// Whether the chip can pull this pin down by itself (not 34 to 39).
bool hasPullDown(int32_t pin);

// The four pin settings, in this order: LED strip, sensor at the first step, at the last
// step, under the stairs.
constexpr uint8_t kPinSettingCount = 4;
extern const Setting kPinSettings[kPinSettingCount];

// Whether the pins in `settings` can be used together: each one allowed for its job, and
// no pin used twice. If not, writes the reason, for the page, to `reason` and returns false.
bool pinsUsable(const Settings& settings, char* reason, size_t size);

// Puts all four pins back to their defaults if they cannot be used together. Returns true
// if it did.
bool repairPins(Settings& settings);

}  // namespace stairs
