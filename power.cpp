#include "power.h"
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include "pin_config.h"
#include "XPowersLib.h"
#include "video.h"
#include "transfer.h"

// After this long asleep, wake briefly and shut down via the PMU
// ("deep sleep": full power off, only PWR button or USB revives).
static const uint64_t ESCALATE_US = 8ULL * 24 * 3600 * 1000000;  // 8 days
static const uint64_t WAKE_BOOT_PIN = 1ULL << 0;                 // GPIO0, low

static XPowersPMU pmu;

static void pmuBegin() {
  Wire.begin(IIC_SDA, IIC_SCL);
  if (!pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    Serial.println("PMU not found");
  }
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

void powerSleep() {
  transferShutdown();
  videoStop();
  esp_sleep_enable_ext1_wakeup(WAKE_BOOT_PIN, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_enable_timer_wakeup(ESCALATE_US);
  Serial.println("Entering sleep");
  Serial.flush();
  esp_deep_sleep_start();
}
