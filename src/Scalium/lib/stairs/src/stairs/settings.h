#pragma once

#include <cstdint>

namespace stairs {

// When the stairs react to movement.
enum class Mode : uint8_t {
  Auto = 0,    // movement lights the stairs between sunset and sunrise only
  Motion = 1,  // movement lights the stairs at any time of day
  On = 2,      // lit all the time
  Off = 3,     // never lit
};

// Every setting the user can change, in one table:
//   name in code, key used for storage and the web interface, lowest, highest, default.
// All settings are whole numbers; that keeps storing, checking and transmitting them to
// one small piece of code each. Keys must stay at 15 characters or fewer (storage limit).
#define STAIRS_SETTINGS(X)                                                                  \
  X(Mode,            "mode",         0,        3,       0)  /* see enum Mode              */ \
  X(Effect,          "effect",       0,        7,       5)  /* see enum EffectId: Lava    */ \
  X(RotateEffects,   "rotate",       0,        1,       0)  /* 1: another look on each walk */ \
  X(Brightness,      "brightness",   1,        100,     33) /* percent                    */ \
  X(Warmth,          "warmth",       0,        100,     85) /* percent, Warm White only   */ \
  X(OnStepMs,        "onStepMs",     20,       1000,    100)                                 \
  X(OffStepMs,       "offStepMs",    20,       1000,    150)                                 \
  X(ExitDelayMs,     "exitDelayMs",  0,        30000,   5000)                                \
  X(IdleTimeoutS,    "idleTimeoutS", 5,        600,     10)                                  \
  X(MinTraverseMs,   "minTravMs",    0,        10000,   2000)                                \
  X(DarkLockMs,      "darkLockMs",   0,        10000,   3000) /* sensors cannot start a walk this soon after the stairs went dark */ \
  X(QuickOff,        "quickOff",     0,        1,       1)  /* 0: far sensor does not end a walk */ \
  X(SwapSensors,     "swapSensors",  0,        1,       0)  /* 1: the two sensors change roles   */ \
  X(SunsetShiftMin,  "sunsetShift",  -180,     180,     0)  /* minutes, negative = earlier */ \
  X(SunriseShiftMin, "sunriseShift", -180,     180,     0)                                   \
  X(LatitudeE4,      "latE4",        -900000,  900000,  498400) /* degrees x 10000, Lviv   */ \
  X(LongitudeE4,     "lonE4",        -1800000, 1800000, 240300)                                \
  X(UnderSensor,     "under",        0,        1,       0)  /* 1: a third sensor watches the space under the stairs */ \
  X(UnderSteps,      "underSteps",   1,        32,      4)  /* steps lit for it, counted from the top */ \
  X(UnderTimeoutS,   "underTimeS",   1,        600,     10) /* they go dark this long after its last movement */ \
  X(Christmas,       "xmas",         0,        1,       0)  /* 1: Christmas looks every day in the hours below */ \
  X(ChristmasStart,  "xmasStart",    0,        1439,    1020) /* minutes after midnight, local time: 17:00 */ \
  X(ChristmasSunset, "xmasSunset",   0,        1,       0)  /* 1: start at today's sunset instead */ \
  X(ChristmasEnd,    "xmasEnd",      0,        1439,    1439) /* 23:59; equal to the start: all day */ \
  X(ChristmasEveryS, "xmasEveryS",   5,        3600,    20) /* seconds each Christmas look is shown */ \
  X(ChristmasBright, "xmasBright",   1,        100,     79) /* percent, for the Christmas looks */ \
  X(SupplyMa,        "supplyMa",     1000,     30000,   10000) /* mA the 5 V supply may give to strip and controller */ \
  X(Steps,           "steps",        1,        32,      14) /* the staircase; together at most kMaxLeds, see shape.h */ \
  X(LedsPerStep,     "ledsPerStep",  1,        300,     36) /* LEDs on each step; both take effect at start-up */ \
  X(PinLed,          "pinLed",       0,        39,      16) /* GPIO numbers; which ones may be chosen: pins.h */ \
  X(PinFirst,        "pinFirst",     0,        39,      19) /* sensor at the first step (the strip starts there) */ \
  X(PinLast,         "pinLast",      0,        39,      17) /* sensor at the last step */ \
  X(PinUnder,        "pinUnder",     0,        39,      21) /* sensor under the stairs */

enum class Setting : uint8_t {
#define X(name, key, lowest, highest, initial) name,
  STAIRS_SETTINGS(X)
#undef X
  Count
};

constexpr uint8_t kSettingCount = uint8_t(Setting::Count);

struct SettingInfo {
  const char* key;
  int32_t lowest;
  int32_t highest;
  int32_t initial;
};

const SettingInfo& settingInfo(Setting setting);

// Setting with the given key, or Setting::Count if there is none.
Setting settingByKey(const char* key);

class Settings {
 public:
  Settings();  // every setting at its default

  int32_t get(Setting setting) const { return values_[uint8_t(setting)]; }

  // Store a value, pulled into the allowed range. Returns true if the setting changed.
  bool set(Setting setting, int32_t value);

  Mode mode() const { return Mode(get(Setting::Mode)); }
  double latitude() const { return get(Setting::LatitudeE4) / 10000.0; }
  double longitude() const { return get(Setting::LongitudeE4) / 10000.0; }

 private:
  int32_t values_[kSettingCount];
};

// Read a whole number such as "-120". Returns false for anything else (empty text, extra
// characters, a number too large to be a setting).
bool parseInt(const char* text, int32_t& value);

}  // namespace stairs
