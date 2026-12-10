#pragma once

#include "stairs/engine.h"

// A running account of what the sensors see and what the stairs do, written to the USB
// serial port (115200 baud), one line per change. It tells the same story as the "What
// happened" list on the web page, so a controller can be checked with nothing but a USB
// cable, before its Wi-Fi is set up: python build.py --monitor
namespace seriallog {

// Call after every engine update. `swapped` is the "Swap the two sensors" setting, which
// decides which pin belongs to which end.
void report(const stairs::EngineState& state, bool swapped);

}  // namespace seriallog
