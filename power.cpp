#include "power.h"
#include <Arduino.h>
#include <Wire.h>
#include "pin_config.h"
#include "XPowersLib.h"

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

// Guarded so a missing PMU can't crash the deep-sleep escalation path.
void powerShutdown() {
  if (pmuReady) pmu.shutdown();
}
