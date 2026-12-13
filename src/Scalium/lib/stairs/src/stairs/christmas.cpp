#include <cmath>
#include <cstddef>

#include "stairs/effects.h"
#include "stairs/noise.h"

// The Christmas looks: the effects of the SmartChristmasTree sketch in the Luminance
// repository, redrawn for a staircase.
//
// The sketch drove a strip of 60 LEDs on a tree and changed effect every ten seconds:
// palette noise, colour waves, two sine waves, a marching rainbow, two blending colours and
// confetti, over a set of colour palettes. Here the same patterns are laid out over the
// steps, "along" running up the stairs and "across" along each step, with three changes for
// a staircase:
//   - People still use the stairs, so no LED goes dark. The black and near-black ends of
//     the palettes are lifted, and the patterns with gaps glow faintly between their bands.
//   - They follow the rules of effects.cpp: no LED changes by more than 3 of 255 from one
//     picture to the next (the tree ran as fast as the chip could go), and every speed fits
//     the restart of the effect clock, so the picture never jumps. Speeds here are whole
//     fractions of the 4096 s clock: 1/16, 1/32 and 1/64 per second, and glows of 6.4 s.
//   - Hard edges and steep climbs inside three palettes are spread out, for the same reason.

namespace stairs {

namespace {

constexpr float kTau = 6.28318530718f;
constexpr float kPi = 3.14159265359f;

// A palette: colours at ascending positions from 0 to 1, blended in between.
struct Stop {
  float at;
  Color color;
};

template <size_t N>
Color paletteAt(const Stop (&stops)[N], float at) {
  if (at <= stops[0].at) return stops[0].color;
  for (size_t i = 1; i < N; ++i) {
    if (at <= stops[i].at) {
      const float span = stops[i].at - stops[i - 1].at;
      return mix(stops[i - 1].color, stops[i].color, (at - stops[i - 1].at) / span);
    }
  }
  return stops[N - 1].color;
}

// FastLED's RainbowColors_p and PartyColors_p, which the sketch used: 16 colours each,
// with the first one again at the end so that they join up.
constexpr Stop kRainbow[] = {
    {0.0f / 16, {255, 0, 0}},   {1.0f / 16, {213, 42, 0}},   {2.0f / 16, {171, 85, 0}},
    {3.0f / 16, {171, 127, 0}}, {4.0f / 16, {171, 171, 0}},  {5.0f / 16, {86, 213, 0}},
    {6.0f / 16, {0, 255, 0}},   {7.0f / 16, {0, 213, 42}},   {8.0f / 16, {0, 171, 85}},
    {9.0f / 16, {0, 86, 170}},  {10.0f / 16, {0, 0, 255}},   {11.0f / 16, {42, 0, 213}},
    {12.0f / 16, {85, 0, 171}}, {13.0f / 16, {127, 0, 129}}, {14.0f / 16, {171, 0, 85}},
    {15.0f / 16, {213, 0, 43}}, {16.0f / 16, {255, 0, 0}}};

constexpr Stop kParty[] = {
    {0.0f / 16, {85, 0, 171}},   {1.0f / 16, {132, 0, 124}}, {2.0f / 16, {181, 0, 75}},
    {3.0f / 16, {229, 0, 27}},   {4.0f / 16, {232, 23, 0}},  {5.0f / 16, {184, 71, 0}},
    {6.0f / 16, {171, 119, 0}},  {7.0f / 16, {171, 171, 0}}, {8.0f / 16, {171, 85, 0}},
    {9.0f / 16, {221, 34, 0}},   {10.0f / 16, {242, 0, 14}}, {11.0f / 16, {194, 0, 62}},
    {12.0f / 16, {143, 0, 113}}, {13.0f / 16, {95, 0, 161}}, {14.0f / 16, {47, 0, 208}},
    {15.0f / 16, {0, 7, 249}},   {16.0f / 16, {85, 0, 171}}};

// The sketch's own palettes (gradients.h), positions turned from 0..255 into 0..1.

// Emerald dragon, its near-black end lifted to a dark green.
constexpr Stop kEmerald[] = {
    {0.0f, {97, 255, 1}}, {101.0f / 255, {47, 133, 1}}, {178.0f / 255, {16, 64, 2}}, {1.0f, {8, 50, 4}}};

constexpr Stop kSunsetReal[] = {
    {0.0f, {120, 0, 0}},           {22.0f / 255, {179, 22, 0}},   {51.0f / 255, {255, 104, 0}},
    {85.0f / 255, {167, 22, 18}},  {135.0f / 255, {100, 0, 103}}, {198.0f / 255, {16, 0, 130}},
    {1.0f, {0, 0, 160}}};

// Pink splash, its two steep climbs from red to magenta spread out a little.
constexpr Stop kPinkSplash[] = {
    {0.0f, {229, 1, 1}},    {0.18f, {242, 4, 63}},   {0.42f, {255, 12, 255}}, {0.50f, {249, 81, 252}},
    {0.58f, {255, 11, 235}}, {0.82f, {244, 5, 68}},  {1.0f, {232, 1, 5}}};

// Landscape, without its black start, and with the sudden edge between grass and sky
// spread into a blend.
constexpr Stop kLandscape[] = {
    {0.0f, {15, 115, 5}},      {0.30f, {79, 213, 1}},     {0.42f, {126, 211, 47}}, {0.62f, {188, 209, 247}},
    {0.72f, {144, 182, 205}},  {0.86f, {59, 117, 250}},   {1.0f, {1, 37, 192}}};

constexpr Stop kBlueCyanYellow[] = {
    {0.0f, {0, 0, 255}}, {63.0f / 255, {0, 55, 255}}, {127.0f / 255, {0, 255, 255}},
    {191.0f / 255, {42, 255, 45}}, {1.0f, {255, 255, 0}}};

constexpr Stop kHult65[] = {
    {0.0f, {247, 176, 247}},  {48.0f / 255, {255, 136, 255}}, {89.0f / 255, {220, 29, 226}},
    {160.0f / 255, {7, 82, 178}}, {216.0f / 255, {1, 124, 109}}, {1.0f, {1, 124, 109}}};

// FastLED's CloudColors_p, mostly dark blue with now and then sky blue and white, as a blend.
constexpr Stop kClouds[] = {
    {0.0f, {0, 0, 139}}, {0.45f, {0, 0, 255}}, {0.72f, {135, 206, 235}}, {0.86f, {173, 216, 230}},
    {1.0f, {255, 255, 255}}};

// Fairy lights: bulbs in these colours on a dark green tree.
constexpr Color kTree{10.0f, 60.0f, 24.0f};
constexpr Color kBulbs[] = {{255, 20, 8}, {255, 150, 24}, {30, 255, 60}, {40, 90, 255}, {255, 40, 140}, {255, 210, 160}};
constexpr uint32_t kBulbCount = sizeof(kBulbs) / sizeof(kBulbs[0]);

float wrap01(float x) { return x - std::floor(x); }

// 0 -> 1 -> 0 while x goes from one whole number to the next: runs through a palette whose
// two ends do not match and back again, without a jump.
float pingPong(float x) {
  const float f = wrap01(x);
  return f < 0.5f ? 2.0f * f : 2.0f - 2.0f * f;
}

Color add(Color a, Color b) {
  return {std::fmin(a.r + b.r, 255.0f), std::fmin(a.g + b.g, 255.0f), std::fmin(a.b + b.b, 255.0f)};
}

// 0 at the first step, 1 at the last.
float alongStairs(const FrameInfo& f, uint8_t step) {
  return f.steps > 1 ? float(step) / float(f.steps - 1) : 0.0f;
}

// Palette noise (noise8_pal): two layers of smooth noise drifting past each other, read
// through a palette.
template <size_t N>
Color paletteNoise(const Stop (&palette)[N], const FrameInfo& f, uint8_t step, float across, uint32_t seed) {
  const float u = across * 1.2f;
  const float v = float(step) * 0.55f;
  const float broad = noise2(u + f.t * 0.0625f, v - f.t * 0.0625f, seed);
  const float fine = noise2(u * 2.1f - f.t * 0.0625f, v * 1.7f + 37.0f, seed + 1);
  return paletteAt(palette, clamp01((0.65f * broad + 0.35f * fine - 0.5f) * 2.0f + 0.5f));
}

// Colour waves (colorwaves): the colours of a palette flowing along the stairs, a slow
// wave of brightness rolling over them. `way` is +1 for up the stairs, -1 for down.
template <size_t N>
Color colourWaves(const Stop (&palette)[N], bool joinsUp, int way, const FrameInfo& f, uint8_t step,
                  float across) {
  const float along = alongStairs(f, step);
  const float x = along * 0.6f + across * 0.08f - float(way) * f.t * (1.0f / 32.0f);
  const Color color = paletteAt(palette, joinsUp ? wrap01(x) : pingPong(x));
  const float wave = 0.5f + 0.5f * std::sin(kTau * (along * 1.5f - float(way) * f.t * 0.0625f) + across * 0.6f);
  return scale(color, 0.55f + 0.45f * wave * wave);
}

// Marching rainbow (rainbow_march and rainbow_beat): the whole rainbow spread over the
// stairs and climbing them, a colour passing each step every 16 s; how far it is spread
// breathes in and out once a minute.
Color rainbow(const FrameInfo& f, uint8_t step, float across) {
  const float spread = 0.8f + 0.2f * std::sin(kTau * f.t / 64.0f);
  return paletteAt(kRainbow, wrap01(alongStairs(f, step) * spread + across * 0.05f - f.t / 16.0f));
}

// Two sine waves (two_sin): a band of one colour climbing the stairs and a band of the
// opposite colour coming down, both colours turning slowly round the colour wheel.
Color twoSines(const FrameInfo& f, uint8_t step, float across) {
  const float along = alongStairs(f, step);
  const float up = 0.5f + 0.5f * std::cos(kTau * (along * 1.3f - f.t / 32.0f) + across * 0.5f);
  const float down = 0.5f + 0.5f * std::cos(kTau * (along * 0.9f + f.t / 32.0f) - across * 0.5f);
  const Color first = paletteAt(kRainbow, wrap01(f.t / 64.0f));
  const Color second = paletteAt(kRainbow, wrap01(f.t / 64.0f + 0.5f));
  Color color = scale(add(first, second), 0.3f);  // a faint glow of both between the bands
  color = add(color, scale(first, 0.7f * smoothstep((up - 0.55f) / 0.45f)));
  return add(color, scale(second, 0.7f * smoothstep((down - 0.55f) / 0.45f)));
}

// Blend wave (blendwave): two colours wandering round the colour wheel, a third of it
// apart, and a soft wave blending one into the other travelling up the stairs.
Color blendWave(const FrameInfo& f, uint8_t step, float across) {
  const float hue = f.t / 64.0f;
  const Color one = paletteAt(kRainbow, wrap01(hue));
  const Color two = paletteAt(kRainbow, wrap01(hue + 0.35f + 0.1f * std::sin(kTau * f.t / 32.0f)));
  const float k = 0.5f + 0.5f * std::sin(kTau * (alongStairs(f, step) * 0.8f - f.t / 16.0f) + across * 0.8f);
  return mix(one, two, smoothstep(k));
}

// Confetti (confetti_pal), as fairy lights: now and then a bulb glows up in one of the
// colours and fades away again, a different colour each time.
Color fairyLights(const FrameInfo& f, uint8_t step, float across) {
  // Every LED is a bulb of its own, told apart by its step and its place on the step.
  const uint32_t bulb = hash32(uint32_t(step) * 4099u + uint32_t(std::lround((across + 1.0f) * 512.0f)));
  // A glow lasts 6.4 s and rises and falls like a sine; 4096 s hold exactly 640 of them, so
  // the glows go on unchanged when the effect clock restarts. Each bulb has its own timing.
  constexpr float kGlowS = 6.4f;
  constexpr uint32_t kGlowsPerClock = 640;
  const float phase = f.t / kGlowS + float(bulb >> 8) * (1.0f / 16777216.0f);
  const float whole = std::floor(phase);
  const uint32_t dice = hash32(bulb ^ ((uint32_t(whole) % kGlowsPerClock) * 0x9E3779B9u));
  if ((dice & 3u) != 0) return kTree;  // three times out of four the bulb rests
  const float rise = std::sin(kPi * (phase - whole));
  return mix(kTree, kBulbs[(dice >> 8) % kBulbCount], rise * rise);
}

}  // namespace

Color christmasColor(EffectId id, const FrameInfo& f, uint8_t step, float across) {
  switch (id) {
    case EffectId::BlendWave:   return blendWave(f, step, across);
    case EffectId::Emerald:     return paletteNoise(kEmerald, f, step, across, 11);
    case EffectId::Party:       return colourWaves(kParty, true, 1, f, step, across);
    case EffectId::Rainbow:     return rainbow(f, step, across);
    case EffectId::Dusk:        return paletteNoise(kSunsetReal, f, step, across, 13);
    case EffectId::Landscape:   return colourWaves(kLandscape, false, -1, f, step, across);
    case EffectId::TwoSines:    return twoSines(f, step, across);
    case EffectId::PinkSplash:  return paletteNoise(kPinkSplash, f, step, across, 15);
    case EffectId::Lagoon:      return colourWaves(kBlueCyanYellow, false, 1, f, step, across);
    case EffectId::FairyLights: return fairyLights(f, step, across);
    case EffectId::Aurora:      return paletteNoise(kHult65, f, step, across, 17);
    case EffectId::Frost:       return paletteNoise(kClouds, f, step, across, 19);
    default:                    break;
  }
  return kTree;
}

}  // namespace stairs
