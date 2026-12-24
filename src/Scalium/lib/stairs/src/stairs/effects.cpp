#include "stairs/effects.h"

#include <cmath>

#include "stairs/noise.h"

// Rule for everything in this file that changes with time.
//
// The effect clock restarts from zero every kEffectClockWrapS (4096) seconds. For the
// restart to be invisible, the picture at t = 4096 must equal the picture at t = 0:
//   - a sine wave must complete a whole number of cycles in 4096 s, and
//   - a noise coordinate must move a whole number of kNoisePeriod (256) units in 4096 s.
// Both hold when every speed is a multiple of 1/16 per second, so only such speeds are
// used below (0.0625, 0.125, 0.1875, 0.25, 0.5, 1.0). The test suite checks the seam.

namespace stairs {

namespace {

constexpr float kTau = 6.28318530718f;

constexpr Color kLightWhite{255.0f, 190.0f, 110.0f};  // Warm White at warmth 0
constexpr Color kDeepAmber{255.0f, 120.0f, 20.0f};    // Warm White at warmth 1
constexpr Color kCandle{255.0f, 128.0f, 26.0f};
constexpr Color kGold{255.0f, 170.0f, 48.0f};
constexpr Color kOrange{255.0f, 96.0f, 14.0f};
constexpr Color kDuskRed{230.0f, 44.0f, 16.0f};
constexpr Color kCoal{110.0f, 14.0f, 0.0f};
constexpr Color kEmber{255.0f, 58.0f, 4.0f};
constexpr Color kAmber{255.0f, 105.0f, 12.0f};
constexpr Color kFlame{255.0f, 150.0f, 36.0f};
constexpr Color kCrust{190.0f, 34.0f, 0.0f};
constexpr Color kMolten{255.0f, 78.0f, 6.0f};
constexpr Color kLavaGlow{255.0f, 175.0f, 56.0f};
constexpr Color kHoney{255.0f, 146.0f, 28.0f};
constexpr Color kPaleGold{255.0f, 206.0f, 112.0f};

// Blend through a list of colours placed at the given positions (ascending, 0..1).
Color gradient(const Color* colors, const float* positions, int count, float at) {
  if (at <= positions[0]) return colors[0];
  for (int i = 1; i < count; ++i) {
    if (at <= positions[i]) {
      const float span = positions[i] - positions[i - 1];
      return mix(colors[i - 1], colors[i], (at - positions[i - 1]) / span);
    }
  }
  return colors[count - 1];
}

Color candlelight(const FrameInfo& f, uint8_t step, float across) {
  const float row = float(step);
  // Two layers of brightness drift per step: a slow swell and a slightly quicker tremble.
  const float swell = noise2(f.t * 0.25f, row * 3.1f, f.seed);
  const float tremble = noise2(f.t * 1.0f, row * 7.3f + 40.0f, f.seed);
  float level = 0.70f + 0.22f * swell + 0.10f * tremble;

  // The brightest point of the step wanders a little left and right of the middle.
  const float centre = (noise2(f.t * 0.5f, row * 1.7f + 90.0f, f.seed) - 0.5f) * 0.6f;
  const float offCentre = across - centre;
  level = clamp01(level * (1.0f - 0.22f * offCentre * offCentre));

  // A dimmer flame is a redder flame.
  Color flame = kCandle;
  flame.g *= 0.80f + 0.20f * level;
  flame.b *= 0.60f + 0.40f * level;
  return scale(flame, level);
}

Color embers(const FrameInfo& f, uint8_t step, float across) {
  const float u = across * 1.4f;
  const float v = float(step) * 0.8f;
  // Two noise layers sliding past each other give patches that form, drift and dissolve.
  const float broad = noise2(u + f.t * 0.125f, v - f.t * 0.0625f, f.seed);
  const float fine = noise2(u * 2.3f - f.t * 0.1875f, v * 1.9f + 31.7f + f.t * 0.0625f, f.seed + 1);
  const float heat = clamp01((0.62f * broad + 0.38f * fine - 0.18f) * 1.45f);

  static const Color colors[] = {kCoal, kEmber, kAmber, kFlame};
  static const float positions[] = {0.0f, 0.45f, 0.80f, 1.0f};
  return gradient(colors, positions, 4, heat);
}

Color sunset(const FrameInfo& f, uint8_t step, float across) {
  float place = f.steps > 1 ? float(step) / float(f.steps - 1) : 0.0f;
  // The whole gradient slides slowly up and down the stairs (one cycle in 16 s) ...
  place += 0.10f * std::sin(kTau * f.t * 0.0625f);
  // ... and a faint shimmer keeps the bands from looking drawn with a ruler.
  place += 0.05f * (noise2(across * 0.8f + f.t * 0.125f, float(step) * 0.9f, f.seed) - 0.5f);

  static const Color colors[] = {kGold, kOrange, kDuskRed};
  static const float positions[] = {0.0f, 0.5f, 1.0f};
  return gradient(colors, positions, 3, clamp01(place));
}

Color goldenTide(const FrameInfo& f, uint8_t step) {
  // A crest every 9 steps, passing a given step every 5.3 s, travelling with the walker.
  const float phase = f.t * 0.1875f - float(f.direction) * float(step) / 9.0f;
  const float wave = 0.5f + 0.5f * std::sin(kTau * phase);
  return scale(mix(kGold, kLightWhite, wave * 0.6f), 0.68f + 0.32f * wave);
}

Color lava(const FrameInfo& f, uint8_t step, float across) {
  const float u = across * 1.1f;
  const float v = float(step) * 0.55f;
  // The surface creeps along the stairs with the walker, a step in 9 s, through a fixed
  // field that bends it, so the glowing veins meander and change shape as they go.
  const float bend = noise2(u * 0.5f, v * 0.5f + 23.0f, f.seed + 2) - 0.5f;
  const float creep = f.t * 0.0625f * float(f.direction);
  const float heat = noise2(u + 1.5f * bend, v - creep + 1.5f * bend, f.seed + 3);
  // The veins are where the noise passes through its middle: thin, bright, branching
  // lines in a dark red crust.
  const float vein = clamp01(1.0f - 5.0f * std::fabs(heat - 0.5f));

  static const Color colors[] = {kCrust, kMolten, kAmber, kLavaGlow};
  static const float positions[] = {0.0f, 0.35f, 0.65f, 1.0f};
  return gradient(colors, positions, 4, vein);
}

Color honey(const FrameInfo& f, uint8_t step, float across) {
  const float u = across * 0.9f;
  const float v = float(step) * 0.45f;
  // A slow swell and a slightly quicker shimmer, drifting in different directions.
  const float swell = noise2(u + f.t * 0.0625f, v - f.t * 0.0625f, f.seed + 4);
  const float shimmer = noise2(u * 2.0f - f.t * 0.125f, v * 1.6f + 57.0f, f.seed + 5);
  const float light = clamp01((0.6f * swell + 0.4f * shimmer - 0.5f) * 1.8f + 0.5f);
  // Deep honey in the hollows, pale gold where the light catches.
  return scale(mix(kHoney, kPaleGold, light), 0.8f + 0.2f * light);
}

Color warmMist(const FrameInfo& f, uint8_t step, float across) {
  const Color white = mix(kLightWhite, kDeepAmber, clamp01(f.warmth));
  const float u = across * 0.8f;
  const float v = float(step) * 0.5f;
  const float drift = noise2(u - f.t * 0.0625f, v + f.t * 0.125f, f.seed + 6);
  const float clear = clamp01((drift - 0.5f) * 1.8f + 0.5f);
  // Where the mist is thicker the light is a little dimmer and a touch more golden.
  return scale(mix(mix(white, kGold, 0.35f), white, clear), 0.72f + 0.28f * clear);
}

// Warm white and yellow looks are shown twice as often as the redder ones.
uint32_t lookWeight(EffectId id) {
  switch (id) {
    case EffectId::WarmWhite:
    case EffectId::GoldenTide:
    case EffectId::Honey:
    case EffectId::WarmMist:
      return 2;
    default:
      break;
  }
  return 1;
}

}  // namespace

EffectId nextLook(EffectId current, uint32_t chance) {
  uint32_t total = 0;
  for (uint8_t e = 0; e < kWarmLookCount; ++e) {
    if (EffectId(e) != current) total += lookWeight(EffectId(e));
  }
  uint32_t pick = hash32(chance) % total;
  for (uint8_t e = 0; e < kWarmLookCount; ++e) {
    const EffectId id = EffectId(e);
    if (id == current) continue;
    if (pick < lookWeight(id)) return id;
    pick -= lookWeight(id);
  }
  return current;
}

EffectId nextChristmasLook(EffectId current, int32_t by) {
  if (!isChristmasLook(current)) return kFirstChristmasLook;
  constexpr int32_t kCount = kChristmasLookCount;
  const int32_t place = (int32_t(current) - kWarmLookCount + by) % kCount;
  return EffectId(kWarmLookCount + (place < 0 ? place + kCount : place));
}

const char* effectName(EffectId id) {
  switch (id) {
    case EffectId::WarmWhite:       return "Warm white";
    case EffectId::Candlelight:     return "Candlelight";
    case EffectId::Embers:          return "Embers";
    case EffectId::Sunset:          return "Sunset";
    case EffectId::GoldenTide:      return "Golden tide";
    case EffectId::Lava:            return "Lava";
    case EffectId::Honey:           return "Honey";
    case EffectId::WarmMist:        return "Warm mist";
    case EffectId::ChristmasTree:   return "Christmas tree";
    case EffectId::TurningGradient: return "Turning gradient";
    case EffectId::BlendWave:       return "Blend wave";
    case EffectId::UkrainianFlag:   return "Ukrainian flag";
    case EffectId::Kaleidoscope:    return "Kaleidoscope";
    case EffectId::Snowman:         return "Snowman";
    case EffectId::Party:           return "Party";
    case EffectId::OceanDepth:      return "Ocean depth";
    case EffectId::RetroSun:        return "Retro sun";
    case EffectId::Emerald:         return "Emerald";
    case EffectId::Present:         return "Present";
    case EffectId::RipplePool:      return "Ripple pool";
    case EffectId::Watercolour:     return "Watercolour";
    case EffectId::Dusk:            return "Dusk";
    case EffectId::Peacock:         return "Peacock";
    case EffectId::StreetLamp:      return "Street lamp";
    case EffectId::CottonCandy:     return "Cotton candy";
    case EffectId::Landscape:       return "Landscape";
    case EffectId::FireAndIce:      return "Fire and ice";
    case EffectId::NeonTunnel:      return "Neon tunnel";
    case EffectId::ChristmasStar:   return "Christmas star";
    case EffectId::PinkSplash:      return "Pink splash";
    case EffectId::JewelSparkle:    return "Jewel sparkle";
    case EffectId::Carpathians:     return "Carpathians";
    case EffectId::Lagoon:          return "Lagoon";
    case EffectId::GiftRibbon:      return "Gift ribbon";
    case EffectId::SoapBubble:      return "Soap bubble";
    case EffectId::Hourglass:       return "Hourglass";
    case EffectId::TwoSines:        return "Two sines";
    case EffectId::StainedGlass:    return "Stained glass";
    case EffectId::PaperLanterns:   return "Paper lanterns";
    case EffectId::BeatingHeart:    return "Beating heart";
    case EffectId::Rainbow:         return "Rainbow";
    case EffectId::CodeRain:        return "Code rain";
    case EffectId::Satin:           return "Satin";
    case EffectId::NorthernLights:  return "Northern lights";
    case EffectId::Pinwheel:        return "Pinwheel";
    case EffectId::Frost:           return "Frost";
    case EffectId::RainbowGarland:  return "Rainbow garland";
    case EffectId::FairyLights:     return "Fairy lights";
    case EffectId::CandyCane:       return "Candy cane";
    case EffectId::DayAndNight:     return "Day and night";
    case EffectId::Aurora:          return "Aurora";
    case EffectId::Fireflies:       return "Fireflies";
    case EffectId::Count:           break;
  }
  return "";
}

namespace {

Color warmColor(EffectId id, const FrameInfo& frame, uint8_t step, float across) {
  switch (id) {
    case EffectId::Candlelight: return candlelight(frame, step, across);
    case EffectId::Embers:      return embers(frame, step, across);
    case EffectId::Sunset:      return sunset(frame, step, across);
    case EffectId::GoldenTide:  return goldenTide(frame, step);
    case EffectId::Lava:        return lava(frame, step, across);
    case EffectId::Honey:       return honey(frame, step, across);
    case EffectId::WarmMist:    return warmMist(frame, step, across);
    default:                    break;
  }
  return mix(kLightWhite, kDeepAmber, clamp01(frame.warmth));
}

}  // namespace

void drawStep(EffectId id, const FrameInfo& frame, uint8_t step, const Row& row) {
  if (!isChristmasLook(id)) {
    row.paint([&](float across) { return warmColor(id, frame, step, across); });
  } else if (!drawChristmasPicture(id, frame, step, row) && !drawShow(id, frame, step, row)) {
    row.paint([&](float across) { return christmasColor(id, frame, step, across); });
  }
}

Color effectColor(EffectId id, const FrameInfo& frame, uint8_t step, float across) {
  Color color;
  drawStep(id, frame, step, {&across, 1, &color});
  return color;
}

}  // namespace stairs
