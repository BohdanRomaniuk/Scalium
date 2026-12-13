#pragma once

#include <cstdint>

#include "stairs/color.h"

namespace stairs {

// The looks the stairs can show, in two groups.
//
// Warm looks light the walks. All of them are warm (red >= green >= blue everywhere) and
// slow: nothing flashes and nothing moves faster than a calm breath. Their numbers are
// stored as the "effect" setting, so a new warm look goes at the end of its group.
//
// Christmas looks are shown one after another in Christmas mode (christmas.cpp). They are
// colourful but just as smooth, and never leave a step dark.
enum class EffectId : uint8_t {
  WarmWhite,    // plain, steady warm white
  Candlelight,  // every step is its own candle, gently wandering in brightness
  Embers,       // deep orange glow with slow brighter patches drifting through it
  Sunset,       // gold at one end of the stairs fading into dusk red at the other
  GoldenTide,   // warm gold with a slow wave of brightness rolling along with the walker
  Lava,         // glowing veins in a dark red crust, creeping along with the walker
  Honey,        // golden yellow with soft, paler light drifting through it
  WarmMist,     // warm white with slow, soft drifts of brightness, like light through linen

  BlendWave,    // two colours wandering round the colour wheel, blending up and down the stairs
  Emerald,      // greens drifting like the needles of a tree
  Party,        // purple, pink, red and gold flowing up the stairs
  Rainbow,      // the whole rainbow spread over the stairs, climbing them
  Dusk,         // red, orange, violet and blue drifting
  Landscape,    // grass green, sky blue and white flowing down the stairs
  TwoSines,     // two bands of colour, one climbing and one descending, crossing each other
  PinkSplash,   // red, pink and magenta drifting
  Lagoon,       // blue, cyan and yellow-green flowing up the stairs
  FairyLights,  // coloured bulbs glowing up and fading away all over a dark green tree
  Aurora,       // pink, violet and teal drifting
  Frost,        // deep blue with icy light drifting through it
  Count
};

constexpr uint8_t kEffectCount = uint8_t(EffectId::Count);
constexpr EffectId kFirstChristmasLook = EffectId::BlendWave;
constexpr uint8_t kWarmLookCount = uint8_t(kFirstChristmasLook);
constexpr uint8_t kChristmasLookCount = kEffectCount - kWarmLookCount;

inline bool isChristmasLook(EffectId id) { return uint8_t(id) >= kWarmLookCount && id != EffectId::Count; }

const char* effectName(EffectId id);

// The look for the next walk when the look changes from walk to walk: one of the warm
// looks, never the one just shown, and the warm white and yellow ones come round twice as
// often as the redder ones. `chance` is any number that differs from one walk to the next.
EffectId nextLook(EffectId current, uint32_t chance);

// The Christmas look that follows `current`, in the order of EffectId, round and round.
// Anything that is not a Christmas look is followed by the first one.
EffectId nextChristmasLook(EffectId current);

// The effect clock runs in seconds and starts again from zero after this many seconds.
// Every effect is built so that the restart is invisible, see effects.cpp.
constexpr double kEffectClockWrapS = 4096.0;

// Everything an effect needs to know about the picture it is drawing.
struct FrameInfo {
  float t = 0.0f;         // effect clock in seconds, 0 <= t < kEffectClockWrapS
  uint8_t steps = 1;      // number of steps on the staircase
  int8_t direction = 1;   // +1: the walker goes from the first step to the last, -1: the other way
  float warmth = 0.5f;    // 0 = lightest white the Warm White look offers, 1 = deepest amber
  uint32_t seed = 0;      // changes from one walk to the next so no two walks look identical
};

// Colour of one LED at full brightness. `across` is the position along the step:
// -1 at one end of the step, 0 in the middle, +1 at the other end.
Color effectColor(EffectId id, const FrameInfo& frame, uint8_t step, float across);

// The same for the Christmas looks only (christmas.cpp); effectColor() hands them on to it.
Color christmasColor(EffectId id, const FrameInfo& frame, uint8_t step, float across);

}  // namespace stairs
