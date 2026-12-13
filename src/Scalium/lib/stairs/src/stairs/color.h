#pragma once

namespace stairs {

// Drive level of one LED, 0..255 per channel. Kept as float until the very last step so
// that fades and slow effects are not limited to the 256 levels the strip accepts.
struct Color {
  float r;
  float g;
  float b;
};

inline Color scale(Color c, float k) { return {c.r * k, c.g * k, c.b * k}; }

inline Color mix(Color a, Color b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// 0 below 0, 1 above 1, and an S-shaped curve with no sudden start or stop in between.
inline float smoothstep(float v) {
  v = clamp01(v);
  return v * v * (3.0f - 2.0f * v);
}

}  // namespace stairs
