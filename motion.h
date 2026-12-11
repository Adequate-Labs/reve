#pragma once

void motionSetup();

// Store the 1..10 shake sensitivity and map it to a milli-g threshold.
// Higher sensitivity = lower threshold for awake shake detection.
void motionSetSensitivity(int sens);

// True once per shake (~500 ms refractory). Poll each loop while awake.
bool motionShakeDetected();
