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
// Christmas looks are shown one after another in Christmas mode, in the order below. They
// are colourful but just as smooth, and never leave a step dark. They come from three places,
// mixed so that every fifth one is a Christmas picture and no two alike follow each other:
//   christmas.cpp           patterns from the Luminance tree, one colour or cloud a step
//   christmas_pictures.cpp  Christmas pictures over the whole staircase
//   shows.cpp               gradients and shows over the whole staircase, for any occasion
enum class EffectId : uint8_t {
  WarmWhite,    // plain, steady warm white
  Candlelight,  // every step is its own candle, gently wandering in brightness
  Embers,       // deep orange glow with slow brighter patches drifting through it
  Sunset,       // gold at one end of the stairs fading into dusk red at the other
  GoldenTide,   // warm gold with a slow wave of brightness rolling along with the walker
  Lava,         // glowing veins in a dark red crust, creeping along with the walker
  Honey,        // golden yellow with soft, paler light drifting through it
  WarmMist,     // warm white with slow, soft drifts of brightness, like light through linen

  ChristmasTree,    // a tree against a red wall, a string of bulbs winding round it, a star on top
  TurningGradient,  // one gradient over everything, its direction going round like a clock's hand
  BlendWave,        // two colours wandering round the colour wheel, blending up and down the stairs
  UkrainianFlag,    // blue above yellow, rippling in a light wind
  Kaleidoscope,     // six mirrored wedges of coloured glass, turning
  Snowman,          // a snowman in a red hat and scarf, snow falling
  Party,            // purple, pink, red and gold flowing up the stairs
  OceanDepth,       // turquoise at the top, deep blue at the bottom, sunlight playing in the water
  RetroSun,         // a striped sun over a neon floor that rolls towards the foot of the stairs
  Emerald,          // greens drifting like the needles of a tree
  Present,          // a red box as high as the stairs, with a golden ribbon and bow
  RipplePool,       // rings from four places running through each other on water
  Watercolour,      // six wet paints wandering and running into each other
  Dusk,             // red, orange, violet and blue drifting
  Peacock,          // teal, emerald, gold and violet flowing up in feathered arcs
  StreetLamp,       // a street lamp on a winter night, snow blowing through its light
  CottonCandy,      // pink, peach, lavender and light blue sliding past in soft puffs
  Landscape,        // grass green, sky blue and white flowing down the stairs
  FireAndIce,       // fire from below and ice from above pushing each other back and forth
  NeonTunnel,       // glowing frames flying out of the middle of the stairs
  ChristmasStar,    // a bright star with a long tail over a town at night
  PinkSplash,       // red, pink and magenta drifting
  JewelSparkle,     // small bulbs twinkling, each in the colour of a gradient behind them
  Carpathians,      // ridge behind ridge at dawn, mist moving through the valleys
  Lagoon,           // blue, cyan and yellow-green flowing up the stairs
  GiftRibbon,       // a ribbon, red outside and gold inside, winding up over green
  SoapBubble,       // the shifting colours of a soap film
  Hourglass,        // coloured sand running through the narrow middle of the stairs
  TwoSines,         // two bands of colour, one climbing and one descending, crossing each other
  StainedGlass,     // a church window, the sun wandering behind it
  PaperLanterns,    // glowing paper lanterns rising into the night
  BeatingHeart,     // a red heart beating, each beat sending a wave of colour outwards
  Rainbow,          // the whole rainbow spread over the stairs, climbing them
  CodeRain,         // green signs running down the stairs in columns
  Satin,            // silk in deep, swaying folds, slowly changing colour
  NorthernLights,   // two curtains of green and violet light waving in the night sky
  Pinwheel,         // a paper pinwheel in four colours, turning
  Frost,            // deep blue with icy light drifting through it
  RainbowGarland,   // a rainbow ribbon wound round the stairs like a garland round a tree
  FairyLights,      // coloured bulbs glowing up and fading away all over a dark green tree
  CandyCane,        // red and white stripes winding up a candy cane
  DayAndNight,      // sunrise, noon, sunset, then the moon and stars: a day in two minutes
  Aurora,           // pink, violet and teal drifting
  Fireflies,        // fireflies wandering through a dark green wood, glowing on and off
  Count
};

constexpr uint8_t kEffectCount = uint8_t(EffectId::Count);
constexpr EffectId kFirstChristmasLook = EffectId::ChristmasTree;
constexpr uint8_t kWarmLookCount = uint8_t(kFirstChristmasLook);
constexpr uint8_t kChristmasLookCount = kEffectCount - kWarmLookCount;

inline bool isChristmasLook(EffectId id) { return uint8_t(id) >= kWarmLookCount && id != EffectId::Count; }

const char* effectName(EffectId id);

// The look for the next walk when the look changes from walk to walk: one of the warm
// looks, never the one just shown, and the warm white and yellow ones come round twice as
// often as the redder ones. `chance` is any number that differs from one walk to the next.
EffectId nextLook(EffectId current, uint32_t chance);

// The Christmas look that follows `current`, in the order of EffectId, round and round: `by`
// places on, or back if negative. Anything that is not a Christmas look is followed by the
// first one.
EffectId nextChristmasLook(EffectId current, int32_t by = 1);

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

// One step of the picture, or a stretch of it.
struct Row {
  const float* across;  // where each LED is along the step: -1 at one end, 0 in the middle, 1 at the other end
  uint16_t count;       // number of LEDs
  Color* colors;        // the look puts their colours here, at full brightness

  // `brush` gives the colour at a place along the step.
  template <typename Brush>
  void paint(Brush brush) const {
    for (uint16_t i = 0; i < count; ++i) colors[i] = brush(across[i]);
  }
  // The same over what is there already: `brush` is given that colour too.
  template <typename Brush>
  void paintOver(Brush brush) const {
    for (uint16_t i = 0; i < count; ++i) colors[i] = brush(across[i], colors[i]);
  }
};

// Draws one step. What is the same for the whole step is worked out only once, which is what
// lets the controller draw the larger pictures 50 times a second.
void drawStep(EffectId id, const FrameInfo& frame, uint8_t step, const Row& row);

// The same for a single LED.
Color effectColor(EffectId id, const FrameInfo& frame, uint8_t step, float across);

// drawStep() hands the Christmas looks on to these, each for the looks of its own file. The last
// two return false for a look that is not theirs.
Color christmasColor(EffectId id, const FrameInfo& frame, uint8_t step, float across);
bool drawChristmasPicture(EffectId id, const FrameInfo& frame, uint8_t step, const Row& row);
bool drawShow(EffectId id, const FrameInfo& frame, uint8_t step, const Row& row);

}  // namespace stairs
