#include "motion.h"
#include <Arduino.h>
#include <Wire.h>
#include <SensorQMI8658.hpp>
#include "pin_config.h"

static SensorQMI8658 motion;
static bool motionReady = false;
static int shakeThresholdMg = 200;   // updated by motionSetSensitivity
static int shakeHoldMs = 200;        // how long deviation must stay over threshold
static const uint32_t REFRACT_MS = 500;

void motionSetup() {
  if (motion.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    motionReady = motion.configAccelerometer(SensorQMI8658::ACC_RANGE_2G,
      SensorQMI8658::ACC_ODR_125Hz, SensorQMI8658::LPF_MODE_0) == 0
      && motion.enableAccelerometer();
  }
  if (!motionReady) Serial.println("Motion setup failed - shake detection unavailable");
}

// Per-dial tables: old "max" feel sits at 5, with headroom above.
// sens 1 = vigorous shake only; sens 10 = hair trigger.
static const int SENS_MG[10]  = {800, 450, 250, 140, 80, 64, 51, 41, 33, 26};
static const int SENS_MS[10]  = {800, 450, 250, 140, 80, 64, 51, 41, 33, 26};

void motionSetSensitivity(int sens) {
  sens = constrain(sens, 1, 10);
  shakeThresholdMg = SENS_MG[sens - 1];
  shakeHoldMs = SENS_MS[sens - 1];
}

static bool shakeSustained(float &avg, uint32_t &overSince, uint32_t holdMs) {
  float x, y, z;
  if (!motion.getAccelerometer(x, y, z)) return false;
  float mag = sqrtf(x * x + y * y + z * z);
  if (!avg) { avg = mag; return false; }
  float dev = fabsf(mag - avg);
  avg += (mag - avg) * 0.1f;
  uint32_t now = millis();
  if (dev * 1000 <= shakeThresholdMg) { overSince = 0; return false; }
  if (!overSince) { overSince = now; return false; }
  return now - overSince >= holdMs;
}

// Shake detector state, file scope so motionResume can reset it — a stale
// avg/overSince from before sleep could fire a phantom shake on wake.
static float avg = 0;
static uint32_t overSince = 0;

bool motionSuspend() {
  if (motionReady) motion.disableAccelerometer();
  return true;
}

void motionResume() {
  if (motionReady) motion.enableAccelerometer();
  avg = 0;
  overSince = 0;
}

bool motionShakeDetected() {
  static uint32_t lastFire = 0;
  static bool armed = true;
  if (!motionReady) return false;
  uint32_t now = millis();
  // Deviation must stay over threshold for shakeHoldMs — brief bumps
  // (setting the ornament down, a knee bounce) never qualify.
  bool sustained = shakeSustained(avg, overSince, shakeHoldMs);
  // After firing, one physical shake keeps the deviation high for a second
  // or more. Stay disarmed until a sample reads quiet (overSince cleared to
  // 0 by shakeSustained), so the same shake can't fire twice.
  if (!armed) {
    if (overSince == 0) armed = true;
    return false;
  }
  if (now - lastFire < REFRACT_MS || !sustained) return false;
  overSince = 0;
  lastFire = now;
  armed = false;
  return true;
}
