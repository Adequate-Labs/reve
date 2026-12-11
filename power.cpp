#include "power.h"
#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>
#include "pin_config.h"
#include "XPowersLib.h"
#include "video.h"
#include "transfer.h"
#include "motion.h"

// After this long asleep, wake briefly and shut down via the PMU
// ("deep sleep": full power off, only PWR button or USB revives).
static const uint32_t ESCALATE_MS = 3UL * 24 * 3600 * 1000;

static XPowersPMU pmu;
static bool pmuReady = false;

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

void powerSleep(bool shakeWake, bool (*buttonPressed)()) {
  transferShutdown();
  Serial.printf("Entering sleep (%d%% battery)\n", powerBatteryPercent());
  uint32_t started = millis();
  for (;;) {
    bool shake = motionShakeDetected();
    if (buttonPressed() || (shakeWake && shake)) return;
    if (millis() - started >= ESCALATE_MS) {
      videoStop();
      Serial.println("Escalating to deep sleep (full power off)");
      Serial.flush();
      if (pmuReady) pmu.shutdown();
      delay(100);
      esp_deep_sleep_start();
    }
    delay(5);
  }
}
