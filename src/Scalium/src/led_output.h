#pragma once

#include <cstdint>

// The LED strip itself, driven by FastLED.
namespace led {

// Set up the data line on this GPIO (one of the pins in stairs/pins.h; any other falls
// back to the default) and switch every LED off. Called once: FastLED cannot move a strip
// to another pin while running.
void begin(uint8_t pin);

// Send a picture: 3 bytes (red, green, blue) for each of config::kLedCount LEDs. If the
// previous picture is still on its way to the strip (about 15 ms), this waits for it.
void show(const uint8_t* rgb);

}  // namespace led
