// Host test for the pure half of sleep.cpp.
// SLEEP_HOST_TEST compiles out the hardware half (esp_sleep, GPIO,
// buttons, PMU), leaving the activity clock, sleepDue, and the adapter
// list's suspend/resume/abort ordering.
#define SLEEP_HOST_TEST
#include "../sleep.cpp"

#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(cond) do { \
  if (!(cond)) { failures++; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

// Fake adapters record their call order into `log`.
static char logBuf[64];
static int logLen = 0;
static void resetLog() { logLen = 0; logBuf[0] = 0; }
static void record(char c) { logBuf[logLen++] = c; logBuf[logLen] = 0; }

static bool susA() { record('a'); return true; }
static bool susB() { record('b'); return true; }
static bool susC() { record('c'); return true; }
static bool susFail() { record('F'); return false; }
static void resA() { record('A'); }
static void resB() { record('B'); }
static void resC() { record('C'); }
static void stopA() { record('x'); }
static void stopC() { record('z'); }

int main() {
  // --- timeout comparison ---
  sleepSetup();
  sleepSetTimeoutMs(1000);
  sleepTestSetNow(5000);
  sleepActivity();                       // clock at 5000
  CHECK(!sleepDue(5999));                // not reached
  CHECK(sleepDue(6000));                 // reached exactly
  CHECK(sleepDue(9000));                 // past
  sleepSetTimeoutMs(0);
  CHECK(!sleepDue(0xFFFFFFF0));          // 0 = never, even far past

  // --- sleepActivity resets the clock ---
  sleepSetTimeoutMs(1000);
  CHECK(sleepDue(6500));
  sleepTestSetNow(6500);
  sleepActivity();
  CHECK(!sleepDue(7499));
  CHECK(sleepDue(7500));

  // --- suspend in registration order, resume in reverse ---
  resetLog();
  CHECK(sleepRegisterSuspend(susA, resA, stopA));
  CHECK(sleepRegisterSuspend(susB, resB, NULL));
  CHECK(sleepRegisterSuspend(susC, resC, stopC));
  CHECK(suspendAll());
  CHECK(std::string(logBuf) == "abc");
  resetLog();
  resumeAll();
  CHECK(std::string(logBuf) == "CBA");

  // --- escalation calls stop() in suspend order, NULLs skipped ---
  resetLog();
  stopAll();
  CHECK(std::string(logBuf) == "xz");

  // --- a failing suspend aborts: later adapters untouched, already-
  //     suspended ones resumed in reverse (display relights, like the
  //     old inline displayOn after a cancelled sleep) ---
  sleepSetup();
  adapterCount = 0;                      // fresh list
  resetLog();
  CHECK(sleepRegisterSuspend(susA, resA, NULL));
  CHECK(sleepRegisterSuspend(susFail, resB, NULL));
  CHECK(sleepRegisterSuspend(susC, resC, NULL));
  CHECK(!suspendAll());
  CHECK(std::string(logBuf) == "aFA");   // c never suspended, B never resumed
  resetLog();
  resumeAll();
  CHECK(std::string(logBuf) == "CBA");   // resumes still walk the full list

  // --- list-full guard ---
  adapterCount = MAX_ADAPTERS;
  CHECK(!sleepRegisterSuspend(susA, resA, NULL));

  if (failures == 0) std::printf("All sleep tests passed\n");
  else std::printf("%d check(s) failed\n", failures);
  return failures ? 1 : 0;
}
