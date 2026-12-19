#pragma once

// AXP2101 power-management chip driver only — sleep orchestration lives
// in the sleep module, which calls powerShutdown() on escalation.

// Call once in setup() after Wire is up (buttonsSetup). Brings up the
// PMU so the battery readings below work.
void powerSetup();

// Battery level 0..100, or -1 if the PMU didn't answer at setup. Reads
// the chip over I2C each call, so use it on redraws, not in tight loops.
int powerBatteryPercent();

// True while USB power is charging the battery.
bool powerCharging();

// Cut all power via the PMU (deep sleep's escalation path). No-op when
// the PMU never answered at setup.
void powerShutdown();
