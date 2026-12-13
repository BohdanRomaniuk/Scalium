#pragma once

#include <cstdint>

namespace stairs {

// Times are seconds since 1970-01-01 00:00 UTC ("Unix time"). Nothing here depends on a
// time zone or on daylight saving time: the sun does not care what the clocks say.

// Days since 1970-01-01 for a calendar date, and back. Valid for any date.
int64_t daysFromCivil(int year, int month, int day);
void civilFromDays(int64_t days, int& year, int& month, int& day);

// Sunrise and sunset of one calendar day at a place on Earth.
struct SunDay {
  bool rises = false;       // false: no sunrise on this day (far north or south)
  bool sets = false;        // false: no sunset on this day
  bool polarNight = false;  // the sun stays below the horizon all day
  int64_t sunriseUtc = 0;
  int64_t sunsetUtc = 0;
};

// Latitude is positive north of the equator, longitude positive east of Greenwich, both
// in degrees. The date is the local calendar date at that place.
SunDay sunTimes(int year, int month, int day, double latitude, double longitude);

// Whether it is night right now, and when that last changed and will next change.
struct SunState {
  bool down = false;          // true between (shifted) sunset and (shifted) sunrise
  bool hasPrevious = false;
  bool hasNext = false;
  bool previousIsSunset = false;
  bool nextIsSunset = false;
  int64_t previousUtc = 0;    // the most recent sunrise or sunset, shift included
  int64_t nextUtc = 0;        // the coming one
};

// `sunsetShiftS` and `sunriseShiftS` move the two events, in seconds: a sunset shift of
// -1800 makes "night" begin half an hour before the real sunset.
SunState sunState(int64_t nowUtc, double latitude, double longitude,
                  int32_t sunsetShiftS, int32_t sunriseShiftS);

// Today's sunset in minutes after local midnight (0..1439), for a clock that shows
// `localMinute` (minutes after local midnight) at `nowUtc`. The difference between the two
// is the time zone, summer time included, so no time zone rule is needed here. -1 if the
// sun does not set today.
int16_t localSunsetMinute(int64_t nowUtc, int16_t localMinute, double latitude, double longitude);

}  // namespace stairs
