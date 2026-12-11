#pragma once

void motionSetup();

// Store the 1..10 shake sensitivity and map it to a milli-g threshold.
// Higher sensitivity = lower threshold. Used by both awake shake
// detection and wake-on-motion arming.
void motionSetSensitivity(int sens);

// True once per shake (~500 ms refractory). Poll each loop while awake.
bool motionShakeDetected();

// Verify a WoM wake was a real shake: after boot, sample the accelerometer
// for up to ~6 s and require a real reciprocating shake — several
// direction-reversing strokes of sensitivity-scaled travel inside a 2 s window.
// False if the motion doesn't qualify (bump, set-down, single wave).
bool motionVerifyShake();

// Put the QMI8658 into wake-on-motion mode: it resets the sensor, keeps
// the accelerometer running at low power, and pulses INT2 (GPIO21) when
// acceleration passes the sensitivity threshold. Call right before chip
// sleep; motionSetup() must run again on the next boot. False if the
// sensor is unavailable.
bool motionArmWakeOnMotion();
