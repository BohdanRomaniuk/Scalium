// Sunrise, sunset and the "is it night" decision.
//
// The expected times were produced with an independent astronomy library (astral 3.2,
// which implements the NOAA solar equations), not with the code under test.

#include <unity.h>

#include <cstdlib>

#include "stairs/sun.h"

using namespace stairs;

namespace {

constexpr double kLvivLat = 49.84, kLvivLon = 24.03;
constexpr int32_t kTwoMinutes = 120;
constexpr int32_t kFiveMinutes = 300;

int64_t utc(int year, int month, int day, int hour = 0, int minute = 0, int second = 0) {
  return daysFromCivil(year, month, day) * 86400 + hour * 3600 + minute * 60 + second;
}

void expectNear(int64_t expected, int64_t actual, int32_t tolerance, const char* what) {
  TEST_ASSERT_INT_WITHIN_MESSAGE(tolerance, 0, int(actual - expected), what);
}

void test_calendar_round_trip() {
  TEST_ASSERT_EQUAL_INT64(0, daysFromCivil(1970, 1, 1));
  TEST_ASSERT_EQUAL_INT64(11016, daysFromCivil(2000, 2, 29));
  TEST_ASSERT_EQUAL_INT64(20795, daysFromCivil(2026, 12, 8));
  for (int64_t days = -800; days < 60000; days += 37) {
    int year = 0, month = 0, day = 0;
    civilFromDays(days, year, month, day);
    TEST_ASSERT_EQUAL_INT64(days, daysFromCivil(year, month, day));
  }
  int year = 0, month = 0, day = 0;
  civilFromDays(daysFromCivil(2028, 2, 29) + 1, year, month, day);
  TEST_ASSERT_EQUAL(2028, year);
  TEST_ASSERT_EQUAL(3, month);
  TEST_ASSERT_EQUAL(1, day);
}

void test_lviv_through_the_year() {
  struct Case {
    int year, month, day;
    int64_t sunrise, sunset;
  };
  const Case cases[] = {
      {2026, 12, 8, 1796710115, 1796739760},   // 06:08:35 and 14:22:40 UTC
      {2026, 6, 21, 1782008141, 1782066940},   // 02:15:41 and 18:35:40 UTC
      {2026, 3, 20, 1773980838, 1774024578},
      {2026, 9, 23, 1790136707, 1790180391},
      {2027, 1, 1, 1798784520, 1798813966},
      {2028, 2, 29, 1835413712, 1835453093},   // leap day
  };
  for (const Case& c : cases) {
    const SunDay sun = sunTimes(c.year, c.month, c.day, kLvivLat, kLvivLon);
    TEST_ASSERT_TRUE(sun.rises);
    TEST_ASSERT_TRUE(sun.sets);
    TEST_ASSERT_FALSE(sun.polarNight);
    expectNear(c.sunrise, sun.sunriseUtc, kTwoMinutes, "sunrise");
    expectNear(c.sunset, sun.sunsetUtc, kTwoMinutes, "sunset");
  }
}

// The controller this firmware replaces showed "Sunrise: 08:07 Sunset: 16:23" (UTC+2) for
// Lviv on 8 December 2026. The same minutes must come out here.
void test_lviv_matches_wled_to_the_minute() {
  const SunDay sun = sunTimes(2026, 12, 8, kLvivLat, kLvivLon);
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 8, 6, 7), sun.sunriseUtc / 60 * 60);
  TEST_ASSERT_EQUAL_INT64(utc(2026, 12, 8, 14, 23), sun.sunsetUtc / 60 * 60);
}

void test_night_and_day_in_lviv() {
  // Sunset on 8 December is at 14:23 UTC, sunrise on the 9th a little after 06:08 UTC.
  TEST_ASSERT_FALSE(sunState(utc(2026, 12, 8, 12, 0), kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_FALSE(sunState(utc(2026, 12, 8, 14, 20), kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(utc(2026, 12, 8, 14, 26), kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(utc(2026, 12, 8, 23, 59), kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(utc(2026, 12, 9, 0, 1), kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(utc(2026, 12, 9, 6, 4), kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_FALSE(sunState(utc(2026, 12, 9, 6, 14), kLvivLat, kLvivLon, 0, 0).down);

  const SunState evening = sunState(utc(2026, 12, 8, 20, 0), kLvivLat, kLvivLon, 0, 0);
  TEST_ASSERT_TRUE(evening.hasPrevious);
  TEST_ASSERT_TRUE(evening.previousIsSunset);
  expectNear(1796739760, evening.previousUtc, kTwoMinutes, "previous event is today's sunset");
  TEST_ASSERT_TRUE(evening.hasNext);
  TEST_ASSERT_FALSE(evening.nextIsSunset);
  expectNear(utc(2026, 12, 9, 6, 9, 30), evening.nextUtc, kTwoMinutes, "next event is tomorrow's sunrise");
}

void test_shifts_move_the_boundaries() {
  const int64_t beforeSunset = utc(2026, 12, 8, 14, 0);  // 23 minutes before sunset
  TEST_ASSERT_FALSE(sunState(beforeSunset, kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(beforeSunset, kLvivLat, kLvivLon, -30 * 60, 0).down);

  const int64_t afterSunset = utc(2026, 12, 8, 14, 40);  // 17 minutes after sunset
  TEST_ASSERT_TRUE(sunState(afterSunset, kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_FALSE(sunState(afterSunset, kLvivLat, kLvivLon, 30 * 60, 0).down);

  const int64_t afterSunrise = utc(2026, 12, 9, 6, 30);  // 21 minutes after sunrise
  TEST_ASSERT_FALSE(sunState(afterSunrise, kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(afterSunrise, kLvivLat, kLvivLon, 0, 45 * 60).down);

  const int64_t beforeSunrise = utc(2026, 12, 9, 5, 50);  // 19 minutes before sunrise
  TEST_ASSERT_TRUE(sunState(beforeSunrise, kLvivLat, kLvivLon, 0, 0).down);
  TEST_ASSERT_FALSE(sunState(beforeSunrise, kLvivLat, kLvivLon, 0, -30 * 60).down);
}

// Far from Greenwich the local day and the UTC day do not line up. The decision must
// still be right, and the neighbouring events must be the real ones.
void test_other_side_of_the_world() {
  // Sydney, 8 December 12:00 UTC = 23:00 local: night.
  SunState s = sunState(utc(2026, 12, 8, 12, 0), -33.87, 151.21, 0, 0);
  TEST_ASSERT_TRUE(s.down);
  expectNear(1796720198, s.previousUtc, kTwoMinutes, "Sydney sunset");
  expectNear(1796755044, s.nextUtc, kTwoMinutes, "Sydney sunrise");
  // Sydney, 8 December 02:00 UTC = 13:00 local: day.
  TEST_ASSERT_FALSE(sunState(utc(2026, 12, 8, 2, 0), -33.87, 151.21, 0, 0).down);

  // Honolulu, 8 December 12:00 UTC = 02:00 local: night.
  s = sunState(utc(2026, 12, 8, 12, 0), 21.31, -157.86, 0, 0);
  TEST_ASSERT_TRUE(s.down);
  expectNear(1796701759, s.previousUtc, kTwoMinutes, "Honolulu sunset");
  expectNear(1796749043, s.nextUtc, kTwoMinutes, "Honolulu sunrise");
  // Honolulu, 8 December 22:00 UTC = noon local: day.
  TEST_ASSERT_FALSE(sunState(utc(2026, 12, 8, 22, 0), 21.31, -157.86, 0, 0).down);

  // Auckland, 21 June 12:00 UTC = midnight local: night.
  s = sunState(utc(2026, 6, 21, 12, 0), -36.85, 174.76, 0, 0);
  TEST_ASSERT_TRUE(s.down);
  expectNear(1782018684, s.previousUtc, kTwoMinutes, "Auckland sunset");
  expectNear(1782070449, s.nextUtc, kTwoMinutes, "Auckland sunrise");
}

void test_far_north() {
  // Reykjavik at midsummer: the sun sets just after midnight UTC and is back before 3.
  SunState s = sunState(utc(2026, 6, 21, 1, 30), 64.15, -21.94, 0, 0);
  TEST_ASSERT_TRUE(s.down);
  expectNear(1782000163, s.previousUtc, kFiveMinutes, "Reykjavik sunset");
  expectNear(1782010574, s.nextUtc, kFiveMinutes, "Reykjavik sunrise");
  TEST_ASSERT_FALSE(sunState(utc(2026, 6, 21, 12, 0), 64.15, -21.94, 0, 0).down);

  // Tromso: no sun at all in December, no night at all in June.
  SunDay winter = sunTimes(2026, 12, 8, 69.65, 18.96);
  TEST_ASSERT_FALSE(winter.rises);
  TEST_ASSERT_FALSE(winter.sets);
  TEST_ASSERT_TRUE(winter.polarNight);
  TEST_ASSERT_TRUE(sunState(utc(2026, 12, 8, 11, 0), 69.65, 18.96, 0, 0).down);
  TEST_ASSERT_TRUE(sunState(utc(2026, 12, 8, 23, 0), 69.65, 18.96, 0, 0).down);

  SunDay summer = sunTimes(2026, 6, 21, 69.65, 18.96);
  TEST_ASSERT_FALSE(summer.rises);
  TEST_ASSERT_FALSE(summer.sets);
  TEST_ASSERT_FALSE(summer.polarNight);
  TEST_ASSERT_FALSE(sunState(utc(2026, 6, 21, 11, 0), 69.65, 18.96, 0, 0).down);
  TEST_ASSERT_FALSE(sunState(utc(2026, 6, 21, 23, 0), 69.65, 18.96, 0, 0).down);
}

// Today's sunset on the local clock, for Christmas hours that start at sunset. The time
// zone comes from the two clocks, so winter and summer time both work without a rule.
void test_sunset_on_the_local_clock() {
  // Lviv, 8 December, 22:00 local (UTC+2): the sunset worked out for that day, two hours on.
  const int64_t sunset = sunTimes(2026, 12, 8, kLvivLat, kLvivLon).sunsetUtc;
  TEST_ASSERT_EQUAL(int((sunset + 7200) / 60 % 1440), localSunsetMinute(utc(2026, 12, 8, 20, 0), 22 * 60, kLvivLat, kLvivLon));
  TEST_ASSERT_INT_WITHIN(2, 16 * 60 + 22, localSunsetMinute(utc(2026, 12, 8, 20, 0), 22 * 60, kLvivLat, kLvivLon));
  // Half past midnight local is still the evening before in UTC: the new day's sunset counts.
  const int16_t next = localSunsetMinute(utc(2026, 12, 8, 22, 30), 30, kLvivLat, kLvivLon);
  TEST_ASSERT_INT_WITHIN(1, 16 * 60 + 23, next);
  // Summer time (UTC+3), 21 June: sunset 18:35:40 UTC, 21:35 local.
  TEST_ASSERT_INT_WITHIN(2, 21 * 60 + 35, localSunsetMinute(utc(2026, 6, 21, 12, 0), 15 * 60, kLvivLat, kLvivLon));
  // West of Greenwich, late in the evening when UTC is already on the next day: New York
  // (UTC-5), 8 December, 23:30 local, sunset about 16:28.
  TEST_ASSERT_INT_WITHIN(3, 16 * 60 + 28, localSunsetMinute(utc(2026, 12, 9, 4, 30), 23 * 60 + 30, 40.71, -74.01));
  // Midnight sun: no sunset at all.
  TEST_ASSERT_EQUAL(-1, localSunsetMinute(utc(2026, 6, 21, 12, 0), 14 * 60, 69.65, 18.96));
}

// Walk through a whole year in Lviv minute by minute around every event: night must begin
// exactly at each sunset and end exactly at each sunrise, with no gaps and no flicker.
void test_every_day_of_the_year_is_consistent() {
  for (int64_t date = daysFromCivil(2026, 1, 1); date <= daysFromCivil(2026, 12, 31); ++date) {
    int year = 0, month = 0, day = 0;
    civilFromDays(date, year, month, day);
    const SunDay sun = sunTimes(year, month, day, kLvivLat, kLvivLon);
    TEST_ASSERT_TRUE(sun.rises && sun.sets);
    TEST_ASSERT_TRUE(sun.sunriseUtc < sun.sunsetUtc);
    // Days in Lviv are between 8 and 16.5 hours long.
    const int64_t length = sun.sunsetUtc - sun.sunriseUtc;
    TEST_ASSERT_TRUE(length > 8 * 3600 && length < 16 * 3600 + 1800);

    TEST_ASSERT_TRUE(sunState(sun.sunriseUtc - 1, kLvivLat, kLvivLon, 0, 0).down);
    TEST_ASSERT_FALSE(sunState(sun.sunriseUtc, kLvivLat, kLvivLon, 0, 0).down);
    TEST_ASSERT_FALSE(sunState(sun.sunsetUtc - 1, kLvivLat, kLvivLon, 0, 0).down);
    TEST_ASSERT_TRUE(sunState(sun.sunsetUtc, kLvivLat, kLvivLon, 0, 0).down);
  }
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_calendar_round_trip);
  RUN_TEST(test_lviv_through_the_year);
  RUN_TEST(test_lviv_matches_wled_to_the_minute);
  RUN_TEST(test_night_and_day_in_lviv);
  RUN_TEST(test_shifts_move_the_boundaries);
  RUN_TEST(test_other_side_of_the_world);
  RUN_TEST(test_far_north);
  RUN_TEST(test_every_day_of_the_year_is_consistent);
  RUN_TEST(test_sunset_on_the_local_clock);
  return UNITY_END();
}
