#include "serial_log.h"

#include <Arduino.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>


namespace seriallog {

namespace {

using stairs::ArmReason;
using stairs::End;
using stairs::EngineState;
using stairs::EventRecord;
using stairs::SensorState;
using stairs::WalkEventType;

bool started = false;
SensorState previous[stairs::kSensorCount];
ArmReason previousReason = ArmReason::WaitingForClock;
bool previousGlowing = false;
stairs::EffectId previousEffect = stairs::EffectId::WarmWhite;
bool eventSeen = false;
uint64_t lastEventAtMs = 0;

// Writes one whole line, starting with the time since start-up to a tenth of a second. A
// line goes out in one piece, so the Wi-Fi task's messages cannot cut into it.
void line(uint64_t atMs, const char* format, ...) __attribute__((format(printf, 2, 3)));
void line(uint64_t atMs, const char* format, ...) {
  char text[200];
  int used = snprintf(text, sizeof text, "%7lu.%lu s  ", static_cast<unsigned long>(atMs / 1000),
                      static_cast<unsigned long>(atMs % 1000 / 100));
  va_list args;
  va_start(args, format);
  vsnprintf(text + used, sizeof text - used - 1, format, args);
  va_end(args);
  size_t length = strlen(text);
  text[length++] = '\n';
  Serial.write(text, length);
}

const char* endName(End end) { return end == End::First ? "first" : "last"; }

// "sensor at the first step (GPIO 19)": where the sensor is, and the pin it is read from.
void sensorName(char* out, size_t size, uint8_t index, const uint8_t pins[]) {
  if (index == uint8_t(stairs::SensorId::Under)) {
    snprintf(out, size, "sensor under the stairs (GPIO %u)", unsigned(pins[index]));
    return;
  }
  snprintf(out, size, "sensor at the %s step (GPIO %u)", index == 0 ? "first" : "last", unsigned(pins[index]));
}

const char* reasonText(ArmReason reason) {
  switch (reason) {
    case ArmReason::Night:
      return "reacting to movement: the sun is down";
    case ArmReason::Day:
      return "resting: the sun is up, movement is ignored until sunset";
    case ArmReason::WaitingForClock:
      return "not reacting to movement yet: waiting for the time from the internet";
    case ArmReason::NoClock:
      return "reacting to movement: no time from the internet, so every hour counts as night";
    case ArmReason::AnyTime:
      return "reacting to movement day and night (React setting)";
    case ArmReason::AlwaysOn:
      return "all steps on (React setting)";
    case ArmReason::SwitchedOff:
      return "switched off (React setting)";
    case ArmReason::Christmas:
      return "Christmas hours: every step lit with the Christmas looks, movement does not matter";
  }
  return "";
}

void reportSensor(const EngineState& state, uint8_t index, const uint8_t pins[]) {
  const SensorState& now = state.sensor[index];
  const SensorState& before = previous[index];
  char name[48];
  sensorName(name, sizeof name, index, pins);
  if (now.stuck && !before.stuck) {
    line(state.uptimeMs, "%s: has reported movement for minutes without a break, ignored until it stops",
         name);
  } else if (now.active && !before.active) {
    line(state.uptimeMs, "%s: movement", name);
  } else if ((before.active || before.stuck) && !now.active && !now.stuck) {
    line(state.uptimeMs, "%s: quiet, after reporting movement for %lu.%lu s", name,
         static_cast<unsigned long>(now.lastPulseMs / 1000),
         static_cast<unsigned long>(now.lastPulseMs % 1000 / 100));
  }
}

void reportEvent(const EventRecord& event) {
  const char* end = endName(event.end);
  const unsigned count = event.count;
  switch (event.type) {
    case WalkEventType::Started:
      line(event.atMs, "  -> lights on, starting at the %s step", end);
      break;
    case WalkEventType::StillMoving:
      line(event.atMs, "  -> movement goes on: lights on, starting at the %s step", end);
      break;
    case WalkEventType::Ignored:
      line(event.atMs, "  -> ignored, the stairs are resting (%u in a row)", count);
      break;
    case WalkEventType::Joined:
      line(event.atMs, "  -> %s step again: now expecting %u arrivals at the other end", end, count);
      break;
    case WalkEventType::BothEnds:
      line(event.atMs, "  -> too soon to be the same person: lights stay on until all is quiet");
      break;
    case WalkEventType::Arrived:
      if (count > 0) {
        line(event.atMs, "  -> one arrived at the %s step, %u more expected", end, count);
      } else {
        line(event.atMs, "  -> walker arrived at the %s step: going dark shortly", end);
      }
      break;
    case WalkEventType::ArrivedAgain:
      line(event.atMs, "  -> more movement at the %s step: the wait starts over", end);
      break;
    case WalkEventType::CameBack:
      line(event.atMs, "  -> %s step during the wait: lights stay on", end);
      break;
    case WalkEventType::Noted:
      line(event.atMs, "  -> nothing changes, waiting for quiet");
      break;
    case WalkEventType::GoingDark:
      line(event.atMs, "  -> going dark, starting at the %s step", end);
      break;
    case WalkEventType::TimedOut:
      line(event.atMs, "  -> no movement for a while: fading out");
      break;
    case WalkEventType::UnderLit:
      line(event.atMs, "  -> somebody under the stairs: the top steps light up");
      break;
    case WalkEventType::UnderDark:
      line(event.atMs, "  -> quiet under the stairs: the top steps go dark");
      break;
    case WalkEventType::ChristmasBegan:
      line(event.atMs, "  -> Christmas hours begin");
      break;
    case WalkEventType::ChristmasEnded:
      line(event.atMs, "  -> Christmas hours are over");
      break;
    case WalkEventType::AfterDark:
      line(event.atMs, "  -> ignored, the stairs have only just gone dark (%u in a row)", count);
      break;
  }
}

}  // namespace

void report(const EngineState& state, const uint8_t pins[stairs::kSensorCount]) {
  if (!started || state.reason != previousReason) {
    line(state.uptimeMs, "%s", reasonText(state.reason));
    previousReason = state.reason;
  }

  for (uint8_t i = 0; i < stairs::kSensorCount; ++i) {
    // The sensor under the stairs is only reported while it is switched on.
    if (i != uint8_t(stairs::SensorId::Under) || state.underEnabled) reportSensor(state, i, pins);
    previous[i] = state.sensor[i];
  }

  // The list is newest first. Print what is new, oldest first. A run of ignored movements
  // is kept as one entry whose time and count go up, so it shows again each time.
  const bool seenBefore = eventSeen;
  const uint64_t seenUpTo = lastEventAtMs;
  for (int i = int(state.eventCount) - 1; i >= 0; --i) {
    if (seenBefore && state.events[i].atMs <= seenUpTo) continue;
    reportEvent(state.events[i]);
  }
  if (state.eventCount > 0) {
    eventSeen = true;
    lastEventAtMs = state.events[0].atMs;
  }

  // The look is chosen as the first step lights up, so this line follows "lights on". In
  // Christmas hours it comes each time the next look begins.
  if (started && state.effect != previousEffect) {
    line(state.uptimeMs, "  -> look: %s", stairs::effectName(state.effect));
  }
  previousEffect = state.effect;

  if (previousGlowing && !state.glowing) line(state.uptimeMs, "  -> all steps dark");
  previousGlowing = state.glowing;
  started = true;
}

}  // namespace seriallog
