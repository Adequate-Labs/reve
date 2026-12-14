#include "power.h"
#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "pin_config.h"
#include "XPowersLib.h"
#include "video.h"
#include "transfer.h"

// After this long asleep, wake briefly and shut down via the PMU
// ("deep sleep": full power off, only PWR button or USB revives).
static const uint32_t ESCALATE_MS = 3UL * 24 * 3600 * 1000;
// How often light sleep wakes briefly to check the expander (top button).
// Longer = lower sleep current but slower/missed quick taps.
static const uint32_t TOP_CHECK_US = 500000;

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

void powerSleep(bool (*buttonPressed)()) {
  transferShutdown();
  if (!videoPause()) {
    Serial.println("Sleep cancelled: video worker did not pause");
    return;
  }
  Serial.printf("Entering light sleep (%d%% battery)\n", powerBatteryPercent());
  Serial.flush();
  esp_err_t error = gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_LOW_LEVEL);
  if (error == ESP_OK) error = esp_sleep_enable_gpio_wakeup();
  if (error == ESP_OK) error = esp_sleep_enable_timer_wakeup(TOP_CHECK_US);
  uint32_t started = millis();
  while (error == ESP_OK) {
    if (buttonPressed()) break;
    if (millis() - started >= ESCALATE_MS) {
      videoStop();
      Serial.println("Escalating to deep sleep (full power off)");
      Serial.flush();
      if (pmuReady) pmu.shutdown();
      delay(100);
      esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
      esp_deep_sleep_start();
    }
    error = esp_light_sleep_start();
  }
  gpio_wakeup_disable(GPIO_NUM_0);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  videoResume();
  if (error != ESP_OK && error != ESP_ERR_SLEEP_REJECT)
    Serial.printf("Light sleep failed: %s\n", esp_err_to_name(error));
}
