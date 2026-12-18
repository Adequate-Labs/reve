#pragma once

#include <stdint.h>

// Input classification for the two physical buttons. Top (index 0) is the
// PWR button read over I2C through the TCA9554 expander; bottom (index 1)
// is the BOOT button on GPIO0, active low. The module knows nothing about
// screens: it only reports debounced edges, Taps, and Holds; the sketch
// maps events to actions.

enum ButtonEvent { BTN_NONE, BTN_PRESSED, BTN_RELEASED, BTN_TAP, BTN_HOLD };

void buttonsSetup();                          // I2C expander config; GPIO0 needs no setup
void buttonsPoll(ButtonEvent out[2]);         // 10 ms throttle + HW reads + buttonsUpdate
ButtonEvent buttonsUpdate(int i, bool raw, uint32_t now);  // pure state machine, host-testable
bool buttonHeld(int i);                       // currently down (debounced)
bool buttonsAnyDown();                        // raw undebounced read — replaces wakeButtonPressed()
int  buttonsHoldProgress(int i, uint32_t now); // 0..25 progress toward hold, 200 ms dead zone inside
void buttonsReset();                          // clear all button state (post-sleep drain)
