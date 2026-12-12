#pragma once

#include <cstdint>

// The LED strip itself, driven by FastLED.
namespace led {

// Set up the output pin and switch every LED off.
void begin();

// Send a picture: 3 bytes (red, green, blue) for each of config::kLedCount LEDs. If the
// previous picture is still on its way to the strip (about 15 ms), this waits for it.
void show(const uint8_t* rgb);

}  // namespace led
