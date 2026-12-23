#pragma once

#include <cstdint>

#include "stairs/color.h"
#include "stairs/effects.h"

// Looks the simulator proposes; the controller does not have them. The whole staircase is one
// picture, 36 LEDs wide and a step high for each row.
//
//   shows.cpp    looks for any occasion, not only Christmas
//   redrawn.cpp  a new version of each of the 20 looks the controller had in 1.7.0, made for a
//                staircase: those were made for one long strip, and give each step one colour or
//                random clouds
//
// They follow the rules of the firmware's own looks (never dark, no jumps, a seamless restart of
// the effect clock, warm looks warm; shows_check.cpp checks it), so a chosen one can move to
// lib/stairs as it is.
namespace shows {

enum class Group : uint8_t { Ukraine, Gradients, Shows, Living, Redrawn };

struct Show {
  const char* name;
  const char* note;
  Group group;
  stairs::Color (*color)(const stairs::FrameInfo& frame, uint8_t step, float across);
  stairs::EffectId redraws = stairs::EffectId::Count;  // Group::Redrawn: the look this one could replace
};

extern const Show kShows[];
extern const int kShowCount;
extern const Show kRedrawn[];
extern const int kRedrawnCount;

inline int showCount() { return kShowCount + kRedrawnCount; }
inline const Show& showAt(int i) { return i < kShowCount ? kShows[i] : kRedrawn[i - kShowCount]; }

}  // namespace shows
