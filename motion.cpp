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

void motionSetSensitivity(int sens) {
  // sens 1 (vigorous shake) -> 1000 mg held for 1 s; sens 10 -> 100 mg, 100 ms
  sens = constrain(sens, 1, 10);
  shakeThresholdMg = map(sens, 1, 10, 1000, 100);
  shakeHoldMs = map(sens, 1, 10, 1000, 100);
}

bool motionArmWakeOnMotion() {
  if (!motionReady) return false;
  // WoM threshold is a single byte of mg (max 255) — the hardware can't
  // demand a vigorous shake, so clamp rather than overflow.
  return motion.configWakeOnMotion(min(shakeThresholdMg, 255),
    SensorQMI8658::ACC_ODR_LOWPOWER_128Hz, SensorQMI8658::INTERRUPT_PIN_2) == 0;
}

// Shared shake-sustained check for the wake verifier: true once deviation
// has stayed over shakeThresholdMg for holdMs.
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

bool motionVerifyShake() {
  if (!motionReady) return false;
  // The triggering shake may already be tailing off when sampling starts
  // (~1 s of boot happens first), so ask for a short sustained burst and
  // watch for a generous window — a bump produces neither.
  uint32_t holdMs = min((uint32_t)shakeHoldMs, 250UL);
  uint32_t deadline = millis() + holdMs + 3000;
  float avg = 0;
  uint32_t overSince = 0;
  while (millis() < deadline) {
    if (shakeSustained(avg, overSince, holdMs)) return true;
    delay(5);
  }
  return false;
}

bool motionShakeDetected() {
  static float avg = 0;
  static uint32_t overSince = 0;
  static uint32_t lastFire = 0;
  uint32_t now = millis();
  // Deviation must stay over threshold for shakeHoldMs — brief bumps
  // (setting the ornament down, a knee bounce) never qualify.
  if (!motionReady || now - lastFire < REFRACT_MS) return false;
  if (!shakeSustained(avg, overSince, shakeHoldMs)) return false;
  overSince = 0;
  lastFire = now;
  return true;
}
