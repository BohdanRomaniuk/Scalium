#pragma once

#include <cstdint>

// The LED strip itself.
namespace led {

// Set up the output pin and switch every LED off.
void begin();

// False while the previous picture is still on its way to the strip (about 15 ms).
bool ready();

// Send a picture: 3 bytes (red, green, blue) for each of config::kLedCount LEDs.
void show(const uint8_t* rgb);

}  // namespace led
