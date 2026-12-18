// Host test for the pure button state machine in buttons.cpp.
// BUTTONS_HOST_TEST compiles out the hardware half (Wire/GPIO/millis),
// leaving buttonsUpdate / buttonsHoldProgress / buttonHeld / buttonsReset.
//
// Event ordering asserted here: a debounced press edge emits BTN_PRESSED;
// a debounced release edge emits exactly one event — BTN_TAP if the hold
// was never consumed, BTN_RELEASED if it was. BTN_HOLD fires once, on the
// first poll at/after pressedAt + HOLD_MS while still down.
#define BUTTONS_HOST_TEST
#include "../buttons.cpp"

#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { \
  if (!(cond)) { failures++; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

int main() {
  // --- tap: press < HOLD_MS, release -> PRESSED, then TAP on release ---
  buttonsReset();
  CHECK(buttonsUpdate(0, true, 0) == BTN_NONE);    // raw edge, debouncing
  CHECK(buttonsUpdate(0, true, 30) == BTN_PRESSED); // debounced press edge
  CHECK(buttonHeld(0));
  CHECK(buttonsUpdate(0, true, 100) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 120) == BTN_NONE);  // release, debouncing
  CHECK(buttonsUpdate(0, false, 150) == BTN_TAP);   // debounced release edge
  CHECK(!buttonHeld(0));
  CHECK(buttonsUpdate(0, false, 200) == BTN_NONE);  // nothing repeats

  // --- hold: cross HOLD_MS while down -> HOLD once; release -> RELEASED ---
  buttonsReset();
  CHECK(buttonsUpdate(1, true, 0) == BTN_NONE);
  CHECK(buttonsUpdate(1, true, 30) == BTN_PRESSED); // pressedAt = 30
  CHECK(buttonsUpdate(1, true, 200) == BTN_NONE);
  CHECK(buttonsUpdate(1, true, 429) == BTN_NONE);   // 399 ms in, not yet
  CHECK(buttonsUpdate(1, true, 430) == BTN_HOLD);   // 400 ms: fires once
  CHECK(buttonsUpdate(1, true, 500) == BTN_NONE);   // no second HOLD
  CHECK(buttonsUpdate(1, false, 510) == BTN_NONE);
  CHECK(buttonsUpdate(1, false, 540) == BTN_RELEASED); // handled: RELEASED only
  CHECK(buttonsUpdate(1, false, 600) == BTN_NONE);

  // --- debounce: raw flicker under DEBOUNCE_MS produces no edges ---
  buttonsReset();
  CHECK(buttonsUpdate(0, true, 0) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 10) == BTN_NONE);
  CHECK(buttonsUpdate(0, true, 20) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 25) == BTN_NONE);
  CHECK(!buttonHeld(0));
  CHECK(buttonsUpdate(0, true, 60) == BTN_NONE);    // changedAt = 25 now stable? no — raw differs, resets
  CHECK(buttonsUpdate(0, true, 90) == BTN_PRESSED); // stable 30 ms after the last raw change
  CHECK(buttonsUpdate(0, false, 120) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 150) == BTN_TAP);

  // --- dead zone + progress ramp (pressedAt = 30 after PRESSED above) ---
  buttonsReset();
  CHECK(buttonsUpdate(1, true, 0) == BTN_NONE);
  CHECK(buttonsUpdate(1, true, 30) == BTN_PRESSED);  // pressedAt = 30
  CHECK(buttonsHoldProgress(1, 100) == 0);           // 70 ms in: dead zone
  CHECK(buttonsHoldProgress(1, 230) == 0);           // 200 ms in: still dead
  CHECK(buttonsHoldProgress(1, 238) == 1);           // ramps: (208-200)*25/200 = 1
  CHECK(buttonsHoldProgress(1, 430) == 25);          // 400 ms: full ring
  CHECK(buttonsHoldProgress(1, 500) == 25);          // capped at 25
  CHECK(buttonsUpdate(1, true, 500) == BTN_HOLD);    // threshold crossing
  CHECK(buttonsHoldProgress(1, 510) == 0);           // handled: ring empties

  // --- re-press after a hold fires cleanly ---
  buttonsReset();
  CHECK(buttonsUpdate(0, true, 0) == BTN_NONE);
  CHECK(buttonsUpdate(0, true, 30) == BTN_PRESSED);
  CHECK(buttonsUpdate(0, true, 430) == BTN_HOLD);
  CHECK(buttonsUpdate(0, false, 440) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 470) == BTN_RELEASED);
  CHECK(buttonsUpdate(0, true, 500) == BTN_NONE);
  CHECK(buttonsUpdate(0, true, 530) == BTN_PRESSED); // fresh press works
  CHECK(buttonsUpdate(0, false, 560) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 590) == BTN_TAP);    // and can tap again

  // --- idle / untouched button reports nothing ---
  buttonsReset();
  CHECK(buttonsUpdate(0, false, 0) == BTN_NONE);
  CHECK(buttonsUpdate(0, false, 1000) == BTN_NONE);
  CHECK(buttonsHoldProgress(0, 1000) == 0);

  if (failures == 0) std::printf("All button tests passed\n");
  else std::printf("%d check(s) failed\n", failures);
  return failures ? 1 : 0;
}
