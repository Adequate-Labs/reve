# Battery and power saving

The ornament runs on a small 3.7 V rechargeable battery (1100 mAh — about
4 watt-hours, similar to a wireless earbud case). A power-management chip
on the board handles charging and can switch parts of the board off. It
can report the battery's voltage and charge level, but it cannot measure
power use directly — the numbers below were measured with a meter during
USB power.

## Battery life

| State | Power used | Estimated runtime |
| --- | --- | --- |
| Playing a video | 82 mA | ~13 hours |
| Sitting in a menu | ~50 mA | ~22 hours |
| Asleep (light sleep, 20 ms button checks) | Latest test: 11 mA from USB, no battery attached; previously 56 mA | Not yet measured on battery |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

## Temporary sleep-current comparison

### Current test: chip deep sleep, bottom-button wake only

`CHIP_SLEEP_POWER_TEST` in `power.cpp` is temporarily `true` and
`SLEEP_POWER_TEST` is `false`. When auto-sleep starts, the display and Wi-Fi
turn off and the video worker pauses as before. Instead of light sleep,
the ESP32 enters chip deep sleep with GPIO0 low (bottom button) as its only
wake source. No periodic checks run. No peripheral rail settings are
changed, the SD card stays powered and mounted up to entry, and this test
does not call the PMU's full power-off function.

Use the same USB supply and meter, with no battery attached. Let the screen
go dark, wait about 30 seconds for the meter to settle, and record the
current or its range. Then tap the bottom button and check that it boots.
Top-button taps and shaking will not wake this test. The normal 3-day
full-power-off countdown is bypassed in this diagnostic mode.

Compare the reading with 5.9 mA from the 2-second light-sleep test. A lower
reading shows a benefit from chip deep sleep, but does not identify a
particular peripheral: retained processor state and pin behavior can also
differ between chip sleep modes. USB may disconnect during chip sleep;
do not open a reconnecting serial monitor during the measurement.

Disable `CHIP_SLEEP_POWER_TEST` before release to restore normal light
sleep and top-button wake. Both diagnostic flags must be `false` for
normal 20 ms button checks.

### Previous test: light-sleep check intervals

With `CHIP_SLEEP_POWER_TEST` disabled and `SLEEP_POWER_TEST` enabled, each
new auto-sleep runs this sequence, timed from sleep entry:

| Time asleep | Button-check interval | USB current, no battery |
| --- | --- | --- |
| 0–60 seconds | 20 ms | 11 mA at 50 s |
| 60–120 seconds | 200 ms | About 7 mA on recheck (initial 39 mA report corrected) |
| 120–180 seconds | 2000 ms | 5.9 mA at 170 s |
| After 180 seconds | 20 ms again | 11 mA at 230 s |

These are reported meter readings, not confirmed time averages. The
corrected results decrease as checks become less frequent, suggesting
wake/check overhead contributes. The two 20 ms readings agree, but the
difference from the earlier 56 mA baseline is unexplained. These results
do not establish battery runtime or identify the remaining load.

Use the same USB meter and supply with no battery attached. Start a timer
when the screen goes dark, leave the device untouched, and record the
average near the end of each minute (or the range if the meter fluctuates).
The screen stays off between stages; serial logs announce transitions but
a serial monitor is not needed.
Use the bottom button to end the test: its direct wake stays enabled in
all stages. Short top-button taps may be missed in the slower stages.
Waking and sleeping again restarts the sequence.

Only the timer interval changes; display, Wi-Fi, video pause, and peripheral
power states stay the same. A large drop with slower checks points toward
wake/check overhead. Similar readings point toward a baseline cost that
needs a separate test; they do not by themselves identify a particular
peripheral. A return to the original reading after 180 seconds checks for
drift in the supply or meter. These measurements do not estimate battery
runtime directly.

Set `SLEEP_POWER_TEST` back to `false` after the comparison and before any
release; that keeps 20 ms checks throughout sleep.

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (Settings → Auto sleep), the
screen turns off and playback pauses. A quick tap of either button wakes it
up. Shaking does not wake it. The video worker is blocked and both processor
cores enter ESP32 light sleep, retaining memory so playback can resume.
The bottom button wakes the processor directly. A timer wakes it every
20 ms to briefly check the top button through its I/O expander, then sleep
again if neither button is pressed. The published board pin mapping does
not provide an ESP32 GPIO for the expander's interrupt output.

This replaces the continuously awake polling version, which was reported
to draw 226 mA. With 20 ms light-sleep checks, the initial report was
56 mA from USB; the later staged test read 11 mA in both 20 ms stages.
No battery was attached, so no charging current is included. The difference
between these runs is unexplained; these are not battery-side readings.
The older 4.3 mA chip-sleep measurement does not apply to this mode.
Button wake has been checked on hardware; battery runtime is not yet measured.

**Deep sleep** — if the ornament stays asleep for 3 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. Hold the top button (or
plug in USB) to power it back on — it starts up like a fresh power-on,
not where you left off.

Waking the display resets the 3-day countdown; the brief timer checks do
not. Total unattended battery life needs remeasurement with the
timer-assisted light-sleep mode.
