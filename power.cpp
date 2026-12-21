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
  if (!pmuReady) return;
  // Nothing reads PMU interrupts, and a pending one holds the IRQ line
  // low through its 10k pull-up, wasting current. Turn them all off.
  pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
  pmu.clearIrqStatus();
  // Outputs with nothing on them (per the board schematic): only test pads
  // or unconnected pins. DC1 is the main 3.3 V supply and DC5 shares the
  // system-supply net, so both stay as they are.
  pmu.disableDC2(); pmu.disableDC3(); pmu.disableDC4();
  pmu.disableALDO2(); pmu.disableALDO3(); pmu.disableALDO4();
  pmu.disableBLDO1(); pmu.disableBLDO2();
  pmu.disableCPUSLDO(); pmu.disableDLDO1(); pmu.disableDLDO2();
  // ALDO1 powers only the analog side of the audio chips and microphones
  // (A3V3), and this firmware has no audio. Re-enable it if audio is added.
  pmu.disableALDO1();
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
