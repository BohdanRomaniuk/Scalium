#pragma once

#include <cstdint>

#include "stairs/color.h"
#include "stairs/effects.h"

// Looks proposed for any occasion, not only Christmas: the whole staircase as one picture.
// Only the simulator has them. They follow the rules of the firmware's own looks (never dark,
// no jumps, a seamless restart of the effect clock; shows_check.cpp checks it), so a chosen one
// can move to lib/stairs as it is.
namespace shows {

enum class Group : uint8_t { Ukraine, Gradients, Shows };

struct Show {
  const char* name;
  const char* note;
  Group group;
  stairs::Color (*color)(const stairs::FrameInfo& frame, uint8_t step, float across);
};

extern const Show kShows[];
extern const int kShowCount;

}  // namespace shows
