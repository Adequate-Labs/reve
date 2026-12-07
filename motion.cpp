#include "motion.h"
#include <Arduino.h>
#include <Wire.h>
#include <SensorQMI8658.hpp>
#include "pin_config.h"

static SensorQMI8658 motion;
static bool motionReady = false;
static int shakeThresholdMg = 200;   // updated by motionSetSensitivity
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
  // sens 1 (vigorous shake) -> 1600 mg, sens 10 -> 200 mg
  shakeThresholdMg = map(constrain(sens, 1, 10), 1, 10, 1600, 200);
}

bool motionArmWakeOnMotion() {
  if (!motionReady) return false;
  // WoM threshold is a single byte of mg (max 255) — the hardware can't
  // demand a vigorous shake, so clamp rather than overflow.
  return motion.configWakeOnMotion(min(shakeThresholdMg, 255),
    SensorQMI8658::ACC_ODR_LOWPOWER_128Hz, SensorQMI8658::INTERRUPT_PIN_2) == 0;
}

bool motionShakeDetected() {
  static float avg = 0;
  static bool seeded = false;
  static uint32_t lastFire = 0;
  uint32_t now = millis();
  if (!motionReady || now - lastFire < REFRACT_MS) return false;
  float x, y, z;
  if (!motion.getAccelerometer(x, y, z)) return false;
  float mag = sqrtf(x * x + y * y + z * z);   // g; ~1.0 when still
  if (!seeded) { avg = mag; seeded = true; }
  float dev = fabsf(mag - avg);
  avg += (mag - avg) * 0.1f;                  // slow follow: deviation = shake
  if (dev * 1000 > shakeThresholdMg) { lastFire = now; return true; }
  return false;
}
