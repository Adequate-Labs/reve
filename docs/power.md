# Battery and power saving

The ornament runs on a small 3.7 V rechargeable battery (1100 mAh — about
4 watt-hours, similar to a wireless earbud case). A power-management chip
on the board handles charging and can switch parts of the board off. It
can report the battery's voltage and charge level, but it cannot measure
power use directly. The readings below were measured directly at the
battery on 2026-12-22.

## Battery life

| State | Battery current | Estimated runtime from full |
| --- | --- | --- |
| Running | 100 mA | ~11 hours |
| Asleep (light sleep, 300 ms button checks) | 4.65 mA, rising to 5 mA during checks | ~9–10 days |
| Deep sleep (board shut down via power chip) | 0.19 mA (190 µA) | ~8 months |

Runtime estimates divide the nominal 1100 mAh capacity by measured current.
They exclude battery self-discharge, aging, and capacity unavailable before
low-voltage cutoff. The light-sleep range uses the baseline and button-check
readings as bounds, not a measured average. These are estimates to depletion,
not safe storage intervals.

## Sleep behavior

Frequent wake/check cycles add to the light-sleep baseline. Shutting down
through the power chip reduces current to 0.19 mA, but loses instant resume
and requires a fresh boot. The board offers no route from the expander's
interrupt output to an ESP32 GPIO, so periodic checks are the only way to
wake on the top button while preserving state in light sleep.

**Current setting:** 300 ms checks (`TOP_CHECK_US` in `sleep.cpp`). The
bottom button still wakes instantly on its edge; a top-button wake needs
the press to overlap a check, i.e. a short press-and-hold rather than a
quick tap.

**Temporary ESP32 deep-sleep experiment:** auto sleep is overridden to
10 seconds idle, regardless of the menu setting. After another 15 seconds
asleep, `TEST_ESP32_DEEP_SLEEP = true` in `sleep.cpp` skips power-chip
shutdown and enters actual ESP32 deep sleep. Existing suspend/stop hooks
still turn off the display, stop networking and motion sensing, and release
the SD card. The power chip and its outputs are otherwise left unchanged.
Only bottom-button (GPIO0, active low) wake is configured; timer checks stop.
The top button retains its hardware power-button behavior, not a configured
ESP32 wake source. Wake starts a fresh boot; the existing cold-power-on-only
logo should be skipped on an ESP32 deep-sleep wake.

For comparison, flash this test build, unplug USB, wait about 25 seconds
without input, and measure steady current directly at the battery. Compare
with the 0.19 mA power-chip shutdown measurement above, then check bottom-
button wake. The serial message before entry is `Test: entering ESP32 deep
sleep; bottom-button wake`. Record the new current separately: the table
above describes the previous power-chip shutdown, not this experiment.
Set `TEST_ESP32_DEEP_SLEEP` to false to restore the power-chip shutdown path.
Normal timings are the selected Auto sleep timeout and shutdown after 3 days
asleep; both timing overrides remain in place for this test.

Note on the power chip (AXP2101): register changes persist for as long as
it has any power — including the battery. Unplugging USB alone does not
reset it; only removing both USB and battery restores defaults. An
experiment switching off unused outputs and all PMU interrupts increased
light-sleep current and froze the fuel gauge until a full power cycle.
Investigate with serial-logged reads, not blind register writes.

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (temporarily overridden as noted
above), the screen turns off and playback pauses. The `sleep` module owns
this whole cycle: it tracks idle time (`sleepActivity`/`sleepPoll`), suspends
each subsystem through registered adapters (display, transfer, video —
resumed in reverse), then enters light sleep. The bottom button wakes it
with a quick tap; the top button needs a short press-and-hold because it
is only checked every 300 ms. Shaking does not wake it.
The video worker is blocked and both processor cores enter ESP32 light
sleep, retaining memory so playback resumes instantly. The bottom button
wakes the processor directly. A timer wakes it every 300 ms to briefly
check the top button through its I/O expander, then sleep again if neither
button is pressed. The published board pin mapping does not provide an
ESP32 GPIO for the expander's interrupt output. The motion sensor is
switched off while asleep (shaking does not wake it anyway), and the
unused touch controller is put to sleep once at boot.

**Deep sleep** — after the shutdown delay (normally 3 days asleep,
temporarily 15 seconds), the ornament shuts the board down through the
power chip. The processor is off, but the battery still supplies 0.19 mA.
Hold the top button (or plug in USB) to power it back on — it starts up
like a fresh power-on, not where you left off.

Waking the display resets the shutdown countdown; the brief timer checks do
not.

## Battery storage

At 0.19 mA, shutdown consumes about 4.56 mAh per day, or 137 mAh per
30 days. A nominally half-charged 1100 mAh battery would reach depletion
in roughly 4 months from this drain alone. Actual time will be shorter
once self-discharge and reduced usable capacity are included.

Do not leave the connected battery uncharged between holiday seasons.
For storage without disconnecting it, shut down promptly, store it around
half charged in a cool, dry place, and check/recharge it every 1–2 months.
Avoid letting it run empty: prolonged over-discharge can permanently damage
a rechargeable lithium battery. Battery protection, if fitted, does not
make indefinite storage safe.

An immediate Storage mode menu action could avoid the normal 3 days of
light-sleep drain, but would have the same 0.19 mA shutdown drain. Year-long
storage without maintenance needs substantially lower drain, such as a
suitable low-leakage battery isolation circuit, while still allowing for
the battery's own self-discharge.

## Open question: top-button wake after long sleep

Observed 2026-12-18: after ~1 h asleep only the bottom button woke the
device (it is a real GPIO wake source; the top button can only be caught
by the 300 ms timer checks). Suspects, in order:

1. I2C bus or expander state degrading across many light-sleep cycles —
  `expanderRead()` in `buttons.cpp` now re-inits Wire + the expander once
  a second on a failed read.
2. Quick taps falling inside the check window — `TOP_CHECK_US` shortened
  500 ms → 300 ms; a wake still needs a ~1 s press-and-hold, and holding
  too long risks the hardware power-cut (ADR-0006).

If the top button still fails after these fixes, serial-log the
`expanderRead()` result during a wake attempt. A dead USB-serial port is
not conclusive — the port can enumerate while the ESP32 is off.
