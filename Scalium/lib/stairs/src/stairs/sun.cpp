#include "stairs/sun.h"

#include <cmath>

// Sunrise and sunset by the method published in the "Almanac for Computers" (United
// States Naval Observatory, 1990). It is the same method WLED uses, with the same
// constants, so both give the same times to within a minute. Accurate to a minute or two
// for dates between 1901 and 2099.

namespace stairs {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegToRad = kPi / 180.0;
constexpr double kRadToDeg = 180.0 / kPi;
constexpr int64_t kSecondsPerDay = 86400;

// At the moment called sunrise or sunset the centre of the sun is this far below the
// horizon: the upper edge of the disc is just visible, lifted by the bending of light in
// the air.
constexpr double kSunAltitudeDeg = -0.83;

double sinDeg(double degrees) { return std::sin(degrees * kDegToRad); }
double cosDeg(double degrees) { return std::cos(degrees * kDegToRad); }
double tanDeg(double degrees) { return std::tan(degrees * kDegToRad); }

double wrap(double value, double period) {
  value = std::fmod(value, period);
  return value < 0.0 ? value + period : value;
}

int64_t floorDiv(int64_t a, int64_t b) {
  const int64_t q = a / b;
  return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q;
}

enum class Outcome { Found, NeverRises, NeverSets };

// One sunrise or sunset. On success `utcHours` is the time of the event in hours counted
// from 00:00 UTC of the given date. East of Greenwich a sunrise can fall before that
// midnight (negative), far west a sunset can fall after the next one (above 24).
Outcome solve(int dayOfYear, double latitude, double longitude, bool rising, double& utcHours) {
  const double lngHour = longitude / 15.0;
  // Rough time of the event, in days since the start of the year.
  const double t = dayOfYear + ((rising ? 6.0 : 18.0) - lngHour) / 24.0;

  // Where the sun is on its yearly path.
  const double meanAnomaly = 0.9856 * t - 3.289;
  const double trueLongitude = wrap(
      meanAnomaly + 1.916 * sinDeg(meanAnomaly) + 0.020 * sinDeg(2.0 * meanAnomaly) + 282.634,
      360.0);

  // The same position measured along the sky's equator, brought into the same quarter of
  // the circle as the true longitude and converted to hours.
  double rightAscension = wrap(kRadToDeg * std::atan(0.91764 * tanDeg(trueLongitude)), 360.0);
  rightAscension += std::floor(trueLongitude / 90.0) * 90.0 - std::floor(rightAscension / 90.0) * 90.0;
  rightAscension /= 15.0;

  // How far north or south of the equator the sun stands.
  const double sinDeclination = 0.39782 * sinDeg(trueLongitude);
  const double cosDeclination = std::cos(std::asin(sinDeclination));

  // How far the Earth must turn between the event and local noon.
  const double cosHourAngle = (sinDeg(kSunAltitudeDeg) - sinDeclination * sinDeg(latitude)) /
                              (cosDeclination * cosDeg(latitude));
  if (cosHourAngle > 1.0) return Outcome::NeverRises;
  if (cosHourAngle < -1.0) return Outcome::NeverSets;
  const double hourAngleDeg = kRadToDeg * std::acos(cosHourAngle);
  const double hourAngle = (rising ? 360.0 - hourAngleDeg : hourAngleDeg) / 15.0;

  // Local time by the sun at that longitude, then shifted to UTC.
  const double localMeanTime = wrap(hourAngle + rightAscension - 0.06571 * t - 6.622, 24.0);
  utcHours = localMeanTime - lngHour;
  return Outcome::Found;
}

}  // namespace

// Date arithmetic by counting days within 400-year cycles of the Gregorian calendar,
// with the year taken to start on 1 March so that the leap day comes last.
int64_t daysFromCivil(int year, int month, int day) {
  year -= month <= 2;
  const int64_t era = (year >= 0 ? year : year - 399) / 400;
  const unsigned yearOfEra = unsigned(year - era * 400);
  const unsigned dayOfYear = (153u * unsigned(month > 2 ? month - 3 : month + 9) + 2u) / 5u + unsigned(day) - 1u;
  const unsigned dayOfEra = yearOfEra * 365u + yearOfEra / 4u - yearOfEra / 100u + dayOfYear;
  return era * 146097 + int64_t(dayOfEra) - 719468;
}

void civilFromDays(int64_t days, int& year, int& month, int& day) {
  days += 719468;
  const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  const unsigned dayOfEra = unsigned(days - era * 146097);
  const unsigned yearOfEra =
      (dayOfEra - dayOfEra / 1460u + dayOfEra / 36524u - dayOfEra / 146096u) / 365u;
  const unsigned dayOfYear = dayOfEra - (365u * yearOfEra + yearOfEra / 4u - yearOfEra / 100u);
  const unsigned monthFromMarch = (5u * dayOfYear + 2u) / 153u;
  day = int(dayOfYear - (153u * monthFromMarch + 2u) / 5u + 1u);
  month = int(monthFromMarch < 10u ? monthFromMarch + 3u : monthFromMarch - 9u);
  year = int(yearOfEra) + int(era) * 400 + (month <= 2 ? 1 : 0);
}

SunDay sunTimes(int year, int month, int day, double latitude, double longitude) {
  const int64_t date = daysFromCivil(year, month, day);
  const int dayOfYear = int(date - daysFromCivil(year, 1, 1)) + 1;
  const int64_t midnightUtc = date * kSecondsPerDay;

  SunDay result;
  double hours = 0.0;

  const Outcome rise = solve(dayOfYear, latitude, longitude, true, hours);
  if (rise == Outcome::Found) {
    result.rises = true;
    result.sunriseUtc = midnightUtc + int64_t(std::floor(hours * 3600.0));
  }
  const Outcome set = solve(dayOfYear, latitude, longitude, false, hours);
  if (set == Outcome::Found) {
    result.sets = true;
    result.sunsetUtc = midnightUtc + int64_t(std::floor(hours * 3600.0));
  }
  result.polarNight = rise == Outcome::NeverRises || set == Outcome::NeverRises;
  return result;
}

SunState sunState(int64_t nowUtc, double latitude, double longitude,
                  int32_t sunsetShiftS, int32_t sunriseShiftS) {
  SunState state;
  const int64_t today = floorDiv(nowUtc, kSecondsPerDay);

  // Look at the days around now and pick the closest event on each side. Two days either
  // way covers every longitude and every allowed shift.
  for (int offset = -2; offset <= 2; ++offset) {
    int year = 0, month = 0, day = 0;
    civilFromDays(today + offset, year, month, day);
    const SunDay sun = sunTimes(year, month, day, latitude, longitude);

    for (int which = 0; which < 2; ++which) {
      const bool isSunset = which == 1;
      if (isSunset ? !sun.sets : !sun.rises) continue;
      const int64_t at = isSunset ? sun.sunsetUtc + sunsetShiftS : sun.sunriseUtc + sunriseShiftS;
      if (at <= nowUtc) {
        if (!state.hasPrevious || at > state.previousUtc) {
          state.hasPrevious = true;
          state.previousUtc = at;
          state.previousIsSunset = isSunset;
        }
      } else if (!state.hasNext || at < state.nextUtc) {
        state.hasNext = true;
        state.nextUtc = at;
        state.nextIsSunset = isSunset;
      }
    }
  }

  if (state.hasPrevious) {
    state.down = state.previousIsSunset;
  } else if (state.hasNext) {
    state.down = !state.nextIsSunset;
  } else {
    // No sunrise or sunset for days: midnight sun or polar night.
    int year = 0, month = 0, day = 0;
    civilFromDays(today, year, month, day);
    state.down = sunTimes(year, month, day, latitude, longitude).polarNight;
  }
  return state;
}

int16_t localSunsetMinute(int64_t nowUtc, int16_t localMinute, double latitude, double longitude) {
  const auto floorDiv = [](int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); };
  // The time zone, from the two clocks: from 12 hours behind UTC to 14 ahead.
  int32_t offsetMin = int32_t(localMinute) - int32_t(floorDiv(nowUtc, 60) - floorDiv(nowUtc, 86400) * 1440);
  if (offsetMin > 14 * 60) offsetMin -= 1440;
  if (offsetMin < -12 * 60) offsetMin += 1440;

  const int64_t localDay = floorDiv(nowUtc + offsetMin * 60, 86400);
  int year = 0, month = 0, day = 0;
  civilFromDays(localDay, year, month, day);
  const SunDay sun = sunTimes(year, month, day, latitude, longitude);
  if (!sun.sets) return -1;
  const int64_t minute = floorDiv(sun.sunsetUtc + offsetMin * 60, 60) - localDay * 1440;
  return int16_t(((minute % 1440) + 1440) % 1440);
}

}  // namespace stairs
