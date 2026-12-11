#pragma once

// Call once in setup() after Wire is up (setupButtons). Brings up the
// AXP2101 power-management chip so the battery readings below work.
void powerSetup();

// Battery level 0..100, or -1 if the PMU didn't answer at setup. Reads
// the chip over I2C each call, so use it on redraws, not in tight loops.
int powerBatteryPercent();

// True while USB power is charging the battery.
bool powerCharging();

void powerSleep(bool shakeWake, bool (*buttonPressed)());
