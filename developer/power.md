# Sleep and power implementation

User instructions and runtime estimates: [Power guide](../docs/power.md). Module boundaries: [ADR 0018](adr/0018-sleep-module.md).

## Ownership and ordering

`sleep.cpp` owns the idle clock, timeout, adapter sequencing, light-sleep loop, and shutdown escalation. The sketch calls `sleepActivity()` on button events and detected shakes, and continuously while TRANSFER is open. `sleepSetTimeoutMs(0)` disables auto sleep.

The sketch registers suspend adapters in this order:

1. Display off; restore display and saved brightness on resume.
2. `transferShutdown()`; no resume hook (Wi-Fi is demand-started).
3. `videoPause()`; `videoResume()` on resume, `videoStop()` on full shutdown.
4. `motionSuspend()`; `motionResume()` on resume.

Suspend runs in registration order. Failure rolls back already-suspended adapters in reverse order and cancels sleep. In particular, a failed 500 ms video pause must not permit sleep during SD access. Normal resume runs in reverse order; stop hooks run in registration order before power-off.

## Wake and shutdown

Light sleep retains RAM and playback state. Bottom is GPIO0, an immediate low-level wake source. Top is read through an I/O expander without a published interrupt route to an ESP32 GPIO, so `TOP_CHECK_US=300000` wakes the processor to check it every 300 ms. The motion sensor is suspended; shaking cannot wake the device. The unused touch controller is put to sleep once at boot, retaining its object so its destructor does not deinitialize the shared I2C bus.

After `ESCALATE_MS=24 h` continuously asleep, stop hooks release SD and `powerShutdown()` requests AXP2101 board shutdown. If it returns, the fallback is ESP32 deep sleep without wake sources. Ordinary board shutdown wakes through PWR or USB and cold-boots; it is not state-preserving ESP32 deep sleep.

On light-sleep exit, disable wake sources, resume adapters, consume the wake press until release, reset button state, and restart the activity clock. Timer-only button checks do not reset the shutdown countdown. Sleep API errors return to the UI rather than an awake polling loop.

`power.cpp` owns AXP2101 initialization, battery/charging readings, and shutdown. It does not own sleep policy.

## Hardware constraints and verification

Battery-terminal measurements on 2026-12-22 with the installed 1100 mAh battery: running 100 mA; light sleep 4.65 mA rising to 5 mA during button checks; power-chip shutdown 0.19 mA. These are measured states, not guaranteed averages or safe storage intervals.

AXP2101 register state persists while either USB or battery supplies power. Removing USB alone does not reset it. Avoid blind writes to power rails or interrupt configuration: log register reads and verify battery readings and wake behavior after changes.

Long-sleep top-button reliability remains a hardware verification item. `buttons.cpp` retries failed expander reads with bus/expander initialization at most once per second. Test with a deliberate short hold, compare bottom wake, and log expander reads if top fails. USB enumeration alone does not establish that the processor is awake. See the [backlog](../TODO.md).
