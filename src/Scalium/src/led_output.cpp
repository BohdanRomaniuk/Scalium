#include "led_output.h"

#include <FastLED.h>

#include <cstring>

#include "stairs/pins.h"
#include "stairs/shape.h"

namespace led {

namespace {

// The picture as FastLED holds it. CRGB is three bytes in red, green, blue order, the same
// layout the engine draws in, so a picture is copied over as it is.
static_assert(sizeof(CRGB) == 3, "CRGB must be 3 bytes: red, green, blue");
// Room for the longest strip; only the first `ledCount` are sent.
CRGB leds[stairs::kMaxLeds];
uint16_t ledCount = 0;

// FastLED takes the pin as a template argument, fixed when the firmware is built. So the
// firmware carries one set-up for every pin the page offers (stairs/pins.h) and picks one
// at start-up; that is why a new LED pin needs a restart.
bool addLedsOn(uint8_t pin) {
  switch (pin) {
#define SCALIUM_ADD_LEDS(p) \
  case p:                   \
    FastLED.addLeds<WS2812B, p, GRB>(leds, ledCount); \
    return true;
    STAIRS_LED_PINS(SCALIUM_ADD_LEDS)
#undef SCALIUM_ADD_LEDS
  }
  return false;
}

}  // namespace

void begin(uint8_t pin, uint16_t count) {
  ledCount = count < stairs::kMaxLeds ? count : stairs::kMaxLeds;
  // WS2812B, colours sent in green-red-blue order. FastLED sends the signal with the
  // ESP32's RMT peripheral, its standard output on this chip. If the strip ever flickers
  // or shows wrong colours, the other output method is FastLED's I2S engine, which sends
  // the whole picture by DMA: put this line just above the call below.
  //   FastLED.setExclusiveDriver<fl::Bus::FLEX_IO, 0>();
  const uint8_t fallback = uint8_t(stairs::settingInfo(stairs::Setting::PinLed).initial);
  if (!addLedsOn(pin)) addLedsOn(fallback);

  // The engine already decides every colour exactly: brightness, the power limit and the
  // spreading of in-between levels over neighbouring LEDs are all done in lib/stairs and
  // covered by its tests. FastLED sends the values unchanged.
  FastLED.setBrightness(255);
  FastLED.setCorrection(UncorrectedColor);
  FastLED.setTemperature(UncorrectedTemperature);
  FastLED.setDither(DISABLE_DITHER);

  FastLED.clear(true);  // every LED off
}

void show(const uint8_t* rgb) {
  std::memcpy(leds, rgb, size_t(ledCount) * sizeof(CRGB));
  FastLED.show();
}

}  // namespace led
