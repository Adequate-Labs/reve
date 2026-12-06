#include "motion.h"
#include <Arduino.h>
#include <Wire.h>
#include <SensorQMI8658.hpp>
#include <math.h>
#include "pin_config.h"

static SensorQMI8658 motion;
static bool motionReady = false;

void motionSetup() {
  if (motion.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    motionReady = motion.configAccelerometer(SensorQMI8658::ACC_RANGE_2G,
      SensorQMI8658::ACC_ODR_125Hz, SensorQMI8658::LPF_MODE_0) == 0
      && motion.enableAccelerometer();
  }
  if (!motionReady) Serial.println("Motion setup failed - dial adjustment unavailable");
}

bool motionPollDial(bool active, int &value) {
  static bool anchored = false;
  static float filteredX = 0, filteredY = 0, lastAngle = 0, position = 0;
  static uint32_t lastPoll = 0;
  if (!motionReady || !active) {
    anchored = false;
    return false;
  }
  uint32_t now = millis();
  if (now - lastPoll < 40) return false;
  lastPoll = now;
  float x, y, z;
  if (!motion.getDataReady() || !motion.getAccelerometer(x, y, z)) return false;
  float magnitude = x * x + y * y + z * z;
  if (magnitude < 0.49f || magnitude > 1.69f || x * x + y * y < 0.1225f) {
    anchored = false;
    return false;
  }
  filteredX = anchored ? filteredX + 0.25f * (x - filteredX) : x;
  filteredY = anchored ? filteredY + 0.25f * (y - filteredY) : y;
  float angle = atan2f(filteredY, filteredX) * RAD_TO_DEG;
  if (!anchored) {
    lastAngle = angle;
    position = value;
    anchored = true;
    return false;
  }
  float delta = angle - lastAngle;
  if (delta > 180) delta -= 360;
  if (delta < -180) delta += 360;
  lastAngle = angle;
  position -= delta / 20.0f;
  float next = constrain(position, 1.0f, 10.0f);
  if (fabsf(next - value) < 0.65f) return false;
  value = lroundf(next);
  return true;
}
