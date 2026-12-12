#include "power.h"
#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include "pin_config.h"
#include "XPowersLib.h"
#include "video.h"
#include "transfer.h"

// After this long asleep, wake briefly and shut down via the PMU
// ("deep sleep": full power off, only PWR button or USB revives).
static const uint32_t ESCALATE_MS = 3UL * 24 * 3600 * 1000;
static const bool CHIP_SLEEP_POWER_TEST = true;
static const bool SLEEP_POWER_TEST = false;
static const uint32_t SLEEP_CHECK_US[] = {20000, 200000, 2000000, 20000};

static XPowersPMU pmu;
static bool pmuReady = false;

static void pmuBegin() {
  Wire.begin(IIC_SDA, IIC_SCL);
  pmuReady = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (!pmuReady) Serial.println("PMU not found");
}

void powerSetup() {
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    rtc_gpio_deinit(GPIO_NUM_0);
    pinMode(0, INPUT_PULLUP);
  }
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
  if (CHIP_SLEEP_POWER_TEST) {
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_err_t error = esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
    if (error == ESP_OK) {
      Serial.println("Chip deep-sleep power test: bottom button reboots; no timer or top-button wake");
      Serial.flush();
      esp_deep_sleep_start();
    }
    Serial.printf("Chip deep-sleep test failed: %s\n", esp_err_to_name(error));
    videoResume();
    return;
  }
  Serial.printf("Entering light sleep (%d%% battery)\n", powerBatteryPercent());
  if (SLEEP_POWER_TEST)
    Serial.println("Sleep power test: 20 / 200 / 2000 ms checks, 60 s each, then 20 ms; bottom button exits");
  Serial.flush();
  esp_err_t error = gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_LOW_LEVEL);
  if (error == ESP_OK) error = esp_sleep_enable_gpio_wakeup();
  if (error == ESP_OK) error = esp_sleep_enable_timer_wakeup(SLEEP_CHECK_US[0]);
  uint32_t started = millis();
  uint32_t stage = 0;
  while (error == ESP_OK) {
    if (buttonPressed()) break;
    uint32_t elapsed = millis() - started;
    uint32_t nextStage = SLEEP_POWER_TEST ? min(elapsed / 60000UL, 3UL) : 0;
    if (nextStage != stage) {
      stage = nextStage;
      error = esp_sleep_enable_timer_wakeup(SLEEP_CHECK_US[stage]);
      Serial.printf("Sleep power test: %lu s, button checks every %lu ms\n",
                    elapsed / 1000UL, SLEEP_CHECK_US[stage] / 1000UL);
      Serial.flush();
      if (error != ESP_OK) break;
    }
    if (elapsed >= ESCALATE_MS) {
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
