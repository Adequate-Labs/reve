#include "power.h"
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <Preferences.h>
#include "pin_config.h"
#include "XPowersLib.h"
#include "video.h"
#include "transfer.h"
#include "motion.h"

// After this long asleep, wake briefly and shut down via the PMU
// ("deep sleep": full power off, only PWR button or USB revives).
static const uint64_t ESCALATE_US = 3ULL * 24 * 3600 * 1000000;  // 3 days
static const uint64_t WAKE_BOOT_PIN = 1ULL << 0;                 // GPIO0, low
static const uint64_t WAKE_MOTION_PIN = 1ULL << 21;              // QMI8658 INT2

static XPowersPMU pmu;
static bool pmuReady = false;

// Survives deep sleep: counts consecutive motion wakes that failed
// verification. A stuck/spurious INT2 would otherwise wake-loop the
// chip and drain the battery — after MAX_FAILS, stop arming WoM so the
// BOOT button stays a working wake source.
static RTC_DATA_ATTR int motionWakeFails = 0;
static const int MAX_MOTION_WAKE_FAILS = 5;

static void pmuBegin() {
  Wire.begin(IIC_SDA, IIC_SCL);
  pmuReady = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (!pmuReady) Serial.println("PMU not found");
}

void powerSetup() {
  pmuBegin();
}

int powerBatteryPercent() {
  return pmuReady ? pmu.getBatteryPercent() : -1;
}

bool powerCharging() {
  return pmuReady && pmu.isCharging();
}

void powerCheckEscalation() {
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) return;
  // Deep-sleep deadline reached: power everything off, display stays dark.
  pmuBegin();
  Serial.println("Escalating to deep sleep (full power off)");
  delay(20);
  pmu.shutdown();
  delay(100);                  // in case shutdown is slow
  esp_deep_sleep_start();      // fallback: still better than staying awake
}

// Re-enter chip sleep with the same wake sources as powerSleep.
static void sleepAgain(bool shakeWake) {
  uint64_t pins = WAKE_BOOT_PIN;
  if (shakeWake && motionArmWakeOnMotion()) pins |= WAKE_MOTION_PIN;
  esp_sleep_enable_ext1_wakeup(pins, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_enable_timer_wakeup(ESCALATE_US);
  Serial.flush();
  esp_deep_sleep_start();
}

// WoM fires on any bump — its threshold byte maxes at 255 mg and it has
// no duration concept. So after a motion wake, prove a real shake is
// still happening before committing to a full boot; otherwise re-sleep
// (display was never initialized, so nothing flickers).
void powerVerifyMotionWake() {
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1) return;
  if (!(esp_sleep_get_ext1_wakeup_status() & WAKE_MOTION_PIN)) {
    motionWakeFails = 0;   // button wake: real user intent
    return;
  }
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setTimeOut(20);
  motionSetup();
  Preferences prefs;
  prefs.begin("settings", true);
  motionSetSensitivity(prefs.getInt("shakeSens", 5));
  prefs.end();
  if (motionVerifyShake()) { motionWakeFails = 0; return; }
  motionWakeFails++;
  Serial.printf("Motion wake #%d without real shake - back to sleep\n",
                motionWakeFails);
  sleepAgain(motionWakeFails < MAX_MOTION_WAKE_FAILS);
}

void powerSleep(bool shakeWake) {
  transferShutdown();
  videoStop();
  // WoM drives INT2 low on motion (initial pin value is high), matching
  // the BOOT button's low-on-press level for ANY_LOW.
  Serial.printf("Entering sleep (%d%% battery)\n", powerBatteryPercent());
  sleepAgain(shakeWake);
}
