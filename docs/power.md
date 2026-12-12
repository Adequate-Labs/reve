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
| Asleep (light sleep, 20 ms button checks) | 56 mA from USB, no battery attached | Not yet measured on battery |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

## Temporary sleep-current comparison

`SLEEP_POWER_TEST` in `power.cpp` is temporarily `true`. Each new auto-sleep
runs this sequence, timed from sleep entry:

| Time asleep | Button-check interval | USB current, no battery |
| --- | --- | --- |
| 0–60 seconds | 20 ms | Previous baseline: 56 mA; repeat for comparison |
| 60–120 seconds | 200 ms | Pending measurement |
| 120–180 seconds | 2000 ms | Pending measurement |
| After 180 seconds | 20 ms again | Confirm return to baseline |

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
to draw 226 mA. With 20 ms light-sleep checks, the reported measurement is
56 mA from USB with no battery attached, so no charging current is included.
At a nominal 5 V this is 0.28 W; it is not a battery-side current reading.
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
