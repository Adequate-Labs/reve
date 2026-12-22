#include "sleep.h"

// SLEEP_HOST_TEST lets a host program compile this file for unit tests:
// it hides the hardware half (esp_sleep, GPIO, buttons, the PMU, millis)
// and keeps the pure half — the activity clock, the timeout comparison,
// and the adapter list's suspend/resume/abort ordering.
#ifdef SLEEP_HOST_TEST
#include <stdint.h>
#define SLEEP_LOG(...)
#else
#include <Arduino.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include "buttons.h"
#include "power.h"
#define SLEEP_LOG(...) Serial.printf(__VA_ARGS__)
#endif

// After this long asleep, wake briefly and shut down via the PMU
// ("deep sleep": full power off, only PWR button or USB revives).
static const uint32_t ESCALATE_MS = 15000;
static const bool TEST_ESP32_DEEP_SLEEP = true;
// How often light sleep wakes briefly to check the expander (top button).
// Longer = lower sleep current but slower/missed quick taps.
static const uint32_t TOP_CHECK_US = 300000;

static const int MAX_ADAPTERS = 8;

struct SleepAdapter {
  bool (*suspend)();
  void (*resume)();
  void (*stop)();   // may be NULL; runs only on deep-sleep escalation
};
static SleepAdapter adapters[MAX_ADAPTERS];
static int adapterCount = 0;

static uint32_t lastActivityMs = 0;
static uint32_t sleepTimeoutMs = 0;   // 0 = never sleep

// Pure half ------------------------------------------------------------

// Time source: millis() on device, a settable clock under host test so
// sleepActivity()/sleepDue() stay testable.
#ifdef SLEEP_HOST_TEST
static uint32_t testNowMs = 0;
void sleepTestSetNow(uint32_t ms) { testNowMs = ms; }
static uint32_t sleepMillis() { return testNowMs; }
#else
static uint32_t sleepMillis() { return millis(); }
#endif

void sleepActivity() {
  lastActivityMs = sleepMillis();
}

void sleepSetTimeoutMs(uint32_t ms) {
  sleepTimeoutMs = ms;
}

// True when the idle timeout has passed; a 0 timeout means never sleep.
bool sleepDue(uint32_t now) {
  return sleepTimeoutMs && now - lastActivityMs >= sleepTimeoutMs;
}

bool sleepRegisterSuspend(bool (*suspend)(), void (*resume)(), void (*stop)()) {
  if (adapterCount >= MAX_ADAPTERS) return false;
  adapters[adapterCount++] = {suspend, resume, stop};
  return true;
}

// Suspend in registration order. A false return aborts: adapters already
// suspended are resumed in reverse (the display comes back on, like the
// old inline displayOn after a cancelled powerSleep), later ones are
// never touched.
static bool suspendAll() {
  for (int i = 0; i < adapterCount; i++) {
    if (adapters[i].suspend && !adapters[i].suspend()) {
      SLEEP_LOG("Sleep cancelled: video worker did not pause\n");
      for (int j = i - 1; j >= 0; j--)
        if (adapters[j].resume) adapters[j].resume();
      return false;
    }
  }
  return true;
}

// Resume in reverse registration order.
static void resumeAll() {
  for (int i = adapterCount - 1; i >= 0; i--)
    if (adapters[i].resume) adapters[i].resume();
}

// Deep-sleep escalation: stop() hooks in suspend order (video stops its
// worker and releases the SD card before power is cut).
static void stopAll() {
  for (int i = 0; i < adapterCount; i++)
    if (adapters[i].stop) adapters[i].stop();
}

void sleepSetup() {
#ifndef SLEEP_HOST_TEST
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    rtc_gpio_deinit(GPIO_NUM_0);
    Serial.println("Woke from ESP32 deep sleep via bottom button");
  }
#endif
  lastActivityMs = sleepMillis();
}

// Hardware half --------------------------------------------------------

#ifndef SLEEP_HOST_TEST

void sleepPoll() {
  if (!sleepDue(millis())) return;
  if (!suspendAll()) return;
  Serial.printf("Entering light sleep (%d%% battery)\n", powerBatteryPercent());
  Serial.flush();
  esp_err_t error = gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_LOW_LEVEL);
  if (error == ESP_OK) error = esp_sleep_enable_gpio_wakeup();
  if (error == ESP_OK) error = esp_sleep_enable_timer_wakeup(TOP_CHECK_US);
  uint32_t started = millis();
  while (error == ESP_OK) {
    if (buttonsAnyDown()) break;
    if (millis() - started >= ESCALATE_MS) {
      if (TEST_ESP32_DEEP_SLEEP) {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
        error = esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
        if (error != ESP_OK) break;
        rtc_gpio_pullup_en(GPIO_NUM_0);
        rtc_gpio_pulldown_dis(GPIO_NUM_0);
      }
      stopAll();
      Serial.println(TEST_ESP32_DEEP_SLEEP
        ? "Test: entering ESP32 deep sleep; bottom-button wake"
        : "Escalating to deep sleep (full power off)");
      Serial.flush();
      if (!TEST_ESP32_DEEP_SLEEP) {
        powerShutdown();
        delay(100);
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
      }
      esp_deep_sleep_start();
    }
    error = esp_light_sleep_start();
  }
  gpio_wakeup_disable(GPIO_NUM_0);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  resumeAll();
  if (error != ESP_OK && error != ESP_ERR_SLEEP_REJECT)
    Serial.printf("Light sleep failed: %s\n", esp_err_to_name(error));
  // Drain buttons still held from the wake press so they don't fire as
  // menu events, then restart the idle clock.
  while (buttonsAnyDown()) delay(5);
  buttonsReset();
  lastActivityMs = millis();
}

#endif // SLEEP_HOST_TEST
