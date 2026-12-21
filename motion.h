#pragma once

void motionSetup();

// Store the 1..10 shake sensitivity and map it to a milli-g threshold.
// Higher sensitivity = lower threshold for awake shake detection.
void motionSetSensitivity(int sens);

// True once per shake; re-arms only after motion settles below threshold.
// Poll each loop while awake.
bool motionShakeDetected();

// Sleep hooks: stop accelerometer sampling while asleep, restart on wake.
bool motionSuspend();
void motionResume();
