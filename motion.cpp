#include "motion.h"
#include <Arduino.h>
#include <Wire.h>
#include <SensorQMI8658.hpp>
#include "pin_config.h"

static SensorQMI8658 motion;
static bool motionReady = false;

void motionSetup() {
  if (motion.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    motionReady = motion.configAccelerometer(SensorQMI8658::ACC_RANGE_2G,
      SensorQMI8658::ACC_ODR_125Hz, SensorQMI8658::LPF_MODE_0) == 0
      && motion.enableAccelerometer();
  }
  if (!motionReady) Serial.println("Motion setup failed - shake detection unavailable");
}
