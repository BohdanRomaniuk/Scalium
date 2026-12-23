#pragma once

namespace stairs {

// The firmware is compiled for size, which would turn the small functions here and in picture.h
// into calls. They run for every LED of every picture, so they are always written out in place.
#define STAIRS_INLINE inline __attribute__((always_inline))

// Drive level of one LED, 0..255 per channel. Kept as float until the very last step so
// that fades and slow effects are not limited to the 256 levels the strip accepts.
struct Color {
  float r;
  float g;
  float b;
};

STAIRS_INLINE Color scale(Color c, float k) { return {c.r * k, c.g * k, c.b * k}; }

STAIRS_INLINE Color mix(Color a, Color b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

STAIRS_INLINE float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// 0 below 0, 1 above 1, and an S-shaped curve with no sudden start or stop in between.
STAIRS_INLINE float smoothstep(float v) {
  v = clamp01(v);
  return v * v * (3.0f - 2.0f * v);
}

// The whole number at or below v.
STAIRS_INLINE int wholeBelow(float v) {
  const int whole = int(v);
  return v < float(whole) ? whole - 1 : whole;
}

// How far v is past that whole number, 0..1.
STAIRS_INLINE float wrap01(float v) { return v - float(wholeBelow(v)); }

}  // namespace stairs
