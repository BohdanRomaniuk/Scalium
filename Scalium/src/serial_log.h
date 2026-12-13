#pragma once

#include "stairs/engine.h"

// A running account of what the sensors see and what the stairs do, written to the USB
// serial port (115200 baud), one line per change. It tells the same story as the "What
// happened" list on the web page, so a controller can be checked with nothing but a USB
// cable, before its Wi-Fi is set up: python build.py --monitor
namespace seriallog {

// Call after every engine update. `pins` are the GPIOs of the sensors at the first step, at
// the last step and under the stairs, with "Swap the two sensors" already taken into account.
void report(const stairs::EngineState& state, const uint8_t pins[stairs::kSensorCount]);

}  // namespace seriallog
