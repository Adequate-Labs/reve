#include "motion.h"
#include <Arduino.h>
#include <Wire.h>
#include <SensorQMI8658.hpp>
#include "pin_config.h"

static SensorQMI8658 motion;
static bool motionReady = false;
static int shakeThresholdMg = 200;   // updated by motionSetSensitivity
static int shakeHoldMs = 200;        // how long deviation must stay over threshold
static int shakeStrokeMm = 40;       // wake verifier: travel per stroke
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
static const int SENS_MM[10]  = {100, 70, 45, 30, 20, 16, 13, 10, 8, 7};

void motionSetSensitivity(int sens) {
  // Three knobs from one dial: deviation threshold (mg), required
  // over-threshold time (ms), and wake-verifier travel per stroke (mm).
  sens = constrain(sens, 1, 10);
  shakeThresholdMg = SENS_MG[sens - 1];
  shakeHoldMs = SENS_MS[sens - 1];
  shakeStrokeMm = SENS_MM[sens - 1];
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

// Gate for a WoM wake: a real shake is reciprocating — several direction
// reversals each covering real travel (like a magic 8 ball). Estimate
// travel by double-integrating the dynamic accel; count a "stroke" when
// an axis's velocity flips sign after >= shakeStrokeMm of travel. Wake only
// when NEED_STROKES land inside a rolling 2 s window, so bumps, being
// set down, or a single wave never qualify.
static const int   NEED_STROKES = 4;
static const uint32_t WINDOW_MS = 2000;
static const float MIN_SPEED = 0.25f;  // m/s — ignore sign near rest

bool motionVerifyShake() {
  if (!motionReady) return false;
  uint32_t deadline = millis() + 6000;
  float base[3] = {0, 0, 0};           // slow EMA of raw accel ~ gravity
  float vel[3] = {0, 0, 0}, pos[3] = {0, 0, 0};
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  int sign[3] = {0, 0, 0};
  uint32_t strokes[NEED_STROKES];
  int nStrokes = 0;
  bool seeded = false;
  uint32_t last = millis();
  while (millis() < deadline) {
    float acc[3];
    if (!motion.getAccelerometer(acc[0], acc[1], acc[2])) { delay(5); continue; }
    uint32_t now = millis();
    float dt = (now - last) / 1000.0f;
    last = now;
    if (!seeded) { memcpy(base, acc, sizeof(base)); seeded = true; continue; }
    for (int i = 0; i < 3; i++) {
      base[i] += (acc[i] - base[i]) * 0.03f;   // track gravity drift
      vel[i] = (vel[i] + (acc[i] - base[i]) * 9.81f * dt) * 0.95f;  // leak kills drift
      pos[i] = (pos[i] + vel[i] * dt) * 0.98f;
      if (pos[i] < lo[i]) lo[i] = pos[i];
      if (pos[i] > hi[i]) hi[i] = pos[i];
      if (fabsf(vel[i]) < MIN_SPEED) continue;
      int s = vel[i] > 0 ? 1 : -1;
      if (sign[i] && s != sign[i]) {           // direction reversed
        if (hi[i] - lo[i] >= shakeStrokeMm / 1000.0f) {  // traveled far enough
          while (nStrokes && now - strokes[0] > WINDOW_MS) {
            memmove(strokes, strokes + 1, --nStrokes * sizeof(uint32_t));
          }
          if (nStrokes < NEED_STROKES) strokes[nStrokes++] = now;
          if (nStrokes >= NEED_STROKES) return true;
        }
        lo[i] = hi[i] = pos[i];
      }
      sign[i] = s;
    }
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
