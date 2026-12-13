// The two small safety nets: giving up on firmware that keeps crashing, and telling the
// controller's own web page from a foreign one.

#include <unity.h>

#include "stairs/boot_guard.h"
#include "stairs/request_guard.h"

using namespace stairs;

namespace {

// What the memory may hold after a power cut: anything.
BootRecord garbage() { return {0xDEADBEEF, 0x12345678}; }

void test_power_up_starts_clean() {
  BootRecord record = garbage();
  TEST_ASSERT_FALSE(recordStart(record, false));
  TEST_ASSERT_EQUAL_UINT32(0, record.earlyCrashes);

  // Garbage is not trusted even if the chip reports a crash.
  record = garbage();
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_EQUAL_UINT32(0, record.earlyCrashes);
}

void test_three_crashes_in_a_row_go_back() {
  BootRecord record = garbage();
  TEST_ASSERT_FALSE(recordStart(record, false));  // installed, first start
  TEST_ASSERT_FALSE(recordStart(record, true));   // crashed once
  TEST_ASSERT_FALSE(recordStart(record, true));   // twice
  TEST_ASSERT_TRUE(recordStart(record, true));    // three times: enough
  // If there was nothing to go back to, the count starts again instead of firing on
  // every start from now on.
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_TRUE(recordStart(record, true));
}

void test_a_healthy_run_forgives_earlier_crashes() {
  BootRecord record = garbage();
  recordStart(record, false);
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_FALSE(recordStart(record, true));
  recordHealthyRun(record);  // this time it stayed up
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_TRUE(recordStart(record, true));
}

void test_an_ordinary_restart_forgives_earlier_crashes() {
  BootRecord record = garbage();
  recordStart(record, false);
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_FALSE(recordStart(record, false));  // restarted from the web page
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_FALSE(recordStart(record, true));
  TEST_ASSERT_TRUE(recordStart(record, true));
}

void test_a_crash_now_and_then_never_goes_back() {
  BootRecord record = garbage();
  recordStart(record, false);
  for (int i = 0; i < 100; ++i) {
    TEST_ASSERT_FALSE(recordStart(record, true));
    recordHealthyRun(record);
  }
}

void test_requests_to_the_controller_itself() {
  TEST_ASSERT_TRUE(hostIsOwn("192.168.1.50", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("192.168.1.50:80", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("192.168.4.1", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("10.0.0.7:8080", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("scalium.local", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("Scalium.LOCAL", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("scalium.local:80", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("scalium", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("SCALIUM:80", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn("", "scalium"));
  TEST_ASSERT_TRUE(hostIsOwn(nullptr, "scalium"));
}

void test_requests_meant_for_another_site() {
  const char* foreign[] = {
      "evil.example",
      "evil.example:80",
      "scalium.evil.example",        // starts like the controller's name
      "scalium.local.evil.example",
      "192.168.1.50.evil.example",   // starts like an address
      "evilscalium",
      "scalium.locals",
      "scaliu",
      "scalium.",
      ".local",
      "connectivitycheck.gstatic.com",
      "captive.apple.com",
      "1.2.3",                       // not a complete address
      "1.2.3.4.5",
      "1.2.3.",
      ".1.2.3",
      "1..2.3",
      "256.1.1.1",
      "1.2.3.1234",
      "3232235826",                  // an address written as one number
      "0x7f.0.0.1",
      "1.2.3.4a",
      " 1.2.3.4",
      "[::1]",
      ":80",
  };
  for (const char* host : foreign) TEST_ASSERT_FALSE_MESSAGE(hostIsOwn(host, "scalium"), host);
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_power_up_starts_clean);
  RUN_TEST(test_three_crashes_in_a_row_go_back);
  RUN_TEST(test_a_healthy_run_forgives_earlier_crashes);
  RUN_TEST(test_an_ordinary_restart_forgives_earlier_crashes);
  RUN_TEST(test_a_crash_now_and_then_never_goes_back);
  RUN_TEST(test_requests_to_the_controller_itself);
  RUN_TEST(test_requests_meant_for_another_site);
  return UNITY_END();
}
