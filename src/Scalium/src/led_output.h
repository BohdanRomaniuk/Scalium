#pragma once

#include <cstdint>

// The LED strip itself, driven by FastLED.
namespace led {

// Set up the data line on this GPIO (one of the pins in stairs/pins.h; any other falls
// back to the default) for `count` LEDs (at most stairs::kMaxLeds), and switch every LED
// off. Called once: FastLED cannot move a strip to another pin while running.
void begin(uint8_t pin, uint16_t count);

// Send a picture: 3 bytes (red, green, blue) for each of the LEDs given to begin(). If the
// previous picture is still on its way to the strip (30 µs per LED), this waits for it.
void show(const uint8_t* rgb);

}  // namespace led
