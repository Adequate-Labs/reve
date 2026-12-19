#include "buttons.h"

// BUTTONS_HOST_TEST lets a host program compile this file for unit tests:
// it hides the hardware half (Wire, GPIO, millis) and keeps the pure state
// machine below, which only needs fixed-width types and bool.
#ifdef BUTTONS_HOST_TEST
#include <stdint.h>
#else
#include <Arduino.h>
#include <Wire.h>
#include "pin_config.h"
#endif

static const uint8_t PWR_ADDRESS = 0x20;   // TCA9554 expander
static const uint8_t PWR_MASK = 1 << 4;    // input bit wired to the PWR button
static const uint32_t DEBOUNCE_MS = 30;
static const uint32_t HOLD_MS = 400;
static const uint32_t DEAD_ZONE_MS = 200;  // ring stays dark this long into a press

struct Button {
  bool raw = false, down = false, handled = false;
  uint32_t changedAt = 0, pressedAt = 0;
};
static Button buttons[2];
static bool expanderReady = false;

// Pure state machine: given the latest raw level and a timestamp, update
// button i's state and return this poll's event. Edges are debounced
// (a raw change must hold DEBOUNCE_MS before it flips `down`). A release
// before HOLD_MS is a Tap; HOLD fires exactly once when the threshold is
// crossed while still down, after which the release is only BTN_RELEASED.
ButtonEvent buttonsUpdate(int i, bool raw, uint32_t now) {
  Button &b = buttons[i];
  if (raw != b.raw) {
    b.raw = raw;
    b.changedAt = now;
  }
  if (now - b.changedAt < DEBOUNCE_MS) return BTN_NONE;
  if (b.down != b.raw) {
    b.down = b.raw;
    if (b.down) {
      b.pressedAt = now;
      b.handled = false;
      return BTN_PRESSED;
    }
    return b.handled ? BTN_RELEASED : BTN_TAP;
  }
  if (b.down && !b.handled && now - b.pressedAt >= HOLD_MS) {
    b.handled = true;
    return BTN_HOLD;
  }
  return BTN_NONE;
}

bool buttonHeld(int i) {
  return buttons[i].down;
}

// Progress 0..25 toward the hold threshold, for the bezel arc. Stays 0
// during the dead zone so a short press never lights the ring. The
// hasHoldAction screen check stays in the sketch — it is policy, not input.
int buttonsHoldProgress(int i, uint32_t now) {
  const Button &b = buttons[i];
  uint32_t elapsed = now - b.pressedAt;
  if (!b.down || b.handled || elapsed <= DEAD_ZONE_MS) return 0;
  uint32_t progress = (elapsed - DEAD_ZONE_MS) * 25 / (HOLD_MS - DEAD_ZONE_MS);
  return progress > 25 ? 25 : (int)progress;
}

void buttonsReset() {
  for (auto &b : buttons) b = {};
}

#ifndef BUTTONS_HOST_TEST

int readExpander(uint8_t reg) {
  Wire.beginTransmission(PWR_ADDRESS);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(PWR_ADDRESS, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

bool writeExpander(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(PWR_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static bool expanderInit() {
  int config = readExpander(3);
  int polarity = readExpander(2);
  expanderReady = config >= 0 && polarity >= 0
    && writeExpander(3, config | PWR_MASK)
    && writeExpander(2, polarity & ~PWR_MASK);
  return expanderReady;
}

void buttonsSetup() {
  pinMode(0, INPUT_PULLUP);
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setTimeOut(20);
  if (!expanderInit()) Serial.println("Button setup failed - check I2C expander");
}

// Read the expander input register, or -1 on failure. A failed read
// triggers one bus+expander re-init (the I2C state can degrade across
// light-sleep cycles), rate-limited to once a second so a dead expander
// doesn't spam the bus.
static int expanderRead() {
  static uint32_t lastRecover = 0;
  if (!expanderReady) expanderInit();
  int input = expanderReady ? readExpander(0) : -1;
  if (input < 0 && millis() - lastRecover >= 1000) {
    lastRecover = millis();
    Wire.begin(IIC_SDA, IIC_SCL);
    if (expanderInit()) input = readExpander(0);
  }
  return input;
}

// Fills out[0]/out[1] with this poll's event per button (BTN_NONE when
// nothing changed). Throttled to one poll per 10 ms like before. If the
// expander never came up — or a read fails — the top button reports
// BTN_NONE but the bottom button keeps working.
void buttonsPoll(ButtonEvent out[2]) {
  static uint32_t lastPoll = 0;
  uint32_t now = millis();
  out[0] = out[1] = BTN_NONE;
  if (now - lastPoll < 10) return;
  lastPoll = now;
  int input = expanderRead();
  out[0] = buttonsUpdate(0, input >= 0 && (input & PWR_MASK), now);
  out[1] = buttonsUpdate(1, digitalRead(0) == LOW, now);
}

// Raw, undebounced read for the sleep path: true while either button is
// physically held. A dead expander still leaves GPIO0 checked.
bool buttonsAnyDown() {
  if (digitalRead(0) == LOW) return true;
  int input = expanderRead();
  return input >= 0 && (input & PWR_MASK);
}

#endif // BUTTONS_HOST_TEST
