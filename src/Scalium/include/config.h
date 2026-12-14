#pragma once

#include <cstdint>

// SCALIUM_VERSION comes from version.txt in the repository root, through extra_script.py.
#ifndef SCALIUM_VERSION
#error "SCALIUM_VERSION is not set: build with PlatformIO, which reads version.txt"
#endif

// Everything that describes this particular staircase and controller board. Values the
// user is expected to tune in daily use are not here: they are settings, changed on the
// web page and listed in lib/stairs/src/stairs/settings.h.

namespace config {

// ---- Wiring (ESP32 DevKit) ----

// The pins of the LED strip and the three motion sensors are settings, chosen on the page
// under "Wiring and power". Defaults: LED strip GPIO 16 ("RX2"), sensor at the first step
// GPIO 19 ("D19"), at the last step GPIO 17 ("TX2"), under the stairs GPIO 21 ("D21"); see
// lib/stairs/src/stairs/settings.h, and pins.h for the pins that may be chosen.

constexpr int8_t kPinStatusLed = 2;      // blue LED on the board; -1 if the board has none
constexpr int8_t kPinSetupButton = 0;    // "BOOT" button on the board; -1 if the board has none

// ---- Staircase ----

// The number of steps and of LEDs on each are settings, chosen on the page under "Wiring and
// power" (14 steps of 36 LEDs to begin with); see lib/stairs/src/stairs/shape.h.

// The strip starts at the bottom step, so the last step is the top of the stairs. The
// sensor under the stairs lights the top steps, the ones over the space below.
constexpr bool kLastStepIsTop = true;

// ---- Power ----

// The picture is dimmed whenever it would need more than the supply can deliver. What the
// supply can deliver is a setting ("Power supply" on the page, 3000 mA to begin with).
constexpr float kControllerMa = 150.0f;    // what the ESP32 takes from the same supply
constexpr float kLedIdleMa = 1.0f;         // one WS2812B showing black
constexpr float kLedFullMa = 55.0f;        // extra for one WS2812B showing full white

// ---- Look and feel that is not worth a setting ----

constexpr uint16_t kFrameMs = 20;           // 50 pictures per second
constexpr uint16_t kFadeInMs = 150;         // a step coming on: quick, so light follows the sensor at once
constexpr uint16_t kFadeOutMs = 700;        // a step going off behind a walker
constexpr uint16_t kTimeoutFadeMs = 2500;   // all steps going off together after a timeout
constexpr uint16_t kChristmasBlendMs = 3000;  // one Christmas look blending into the next

// ---- Clock ----

// Until the clock has been set from the internet the controller cannot know whether it
// is night. It gives the clock this long after start-up, during which movement is
// ignored in Auto mode; after that it treats every hour as night, so that a house
// without internet still gets its stairs lit.
constexpr uint32_t kClockGraceMs = 20000;

// The time zone, for the Christmas hours, which are set in local time. Sunrise and sunset
// are worked out in UTC and need none. This is Lviv (Europe/Kyiv): UTC+2, and UTC+3 from
// the last Sunday of March to the last Sunday of October. Elsewhere: the POSIX "TZ" rule of
// the place, listed for every zone in https://github.com/nayarsystems/posix_tz_db (zones.csv).
constexpr char kTimeZone[] = "EET-2EEST,M3.5.0/3,M10.5.0/4";

constexpr char kNtpServer1[] = "pool.ntp.org";
constexpr char kNtpServer2[] = "time.google.com";
constexpr char kNtpServer3[] = "time.cloudflare.com";

// ---- Network ----

constexpr char kHostname[] = "scalium";         // http://scalium.local
constexpr char kSetupNetwork[] = "Scalium-Setup";  // Wi-Fi network opened for setting up

// With Wi-Fi details that have never worked, the setup network opens this long after
// start-up (network.cpp explains when it opens and when it does not) ...
constexpr uint32_t kSetupOfferAfterMs = 30000;
// ... and it closes once no phone has been connected to it for this long.
constexpr uint32_t kSetupOpenForMs = 600000;

}  // namespace config
