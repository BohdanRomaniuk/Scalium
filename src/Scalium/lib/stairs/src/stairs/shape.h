#pragma once

#include <cstddef>
#include <cstdint>

#include "stairs/renderer.h"
#include "stairs/settings.h"

// The shape of the staircase: how many steps, and how many LEDs on each. Both are settings,
// chosen on the page under "Wiring and power". The strip and the engine are set up for them
// at start-up, so a change restarts the controller.
namespace stairs {

// The most LEDs the firmware drives. A WS2812B strip takes 30 µs per LED to receive a
// picture: 1000 LEDs take 30 ms, a little more than the 20 ms between two pictures, which
// still looks smooth. The pictures also take 6 bytes of memory per LED.
constexpr uint16_t kMaxLeds = 1000;

// The steps as the settings describe them, one after another along the strip.
Layout layoutOf(const Settings& settings);

// Whether the steps and LEDs in `settings` stay within kMaxLeds. If not, writes the reason,
// for the page, to `reason` and returns false.
bool shapeUsable(const Settings& settings, char* reason, size_t size);

// Puts the number of steps and of LEDs per step back to their defaults if together they
// are too many. Returns true if it did.
bool repairShape(Settings& settings);

// Whether the two settings describe a different staircase.
bool shapeDiffers(const Settings& a, const Settings& b);

}  // namespace stairs
