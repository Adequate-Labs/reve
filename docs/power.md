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
| Asleep (light sleep, brief button checks) | Needs remeasurement | Not yet measured |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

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
to draw 226 mA. The new light-sleep version has not been measured yet; neither
that reading nor the older 4.3 mA chip-sleep measurement predicts its battery
life. Measure sleep current and check both buttons on hardware before
relying on a runtime estimate. If measuring through USB, distinguish board
consumption from battery-charging current.

**Deep sleep** — if the ornament stays asleep for 3 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. Hold the top button (or
plug in USB) to power it back on — it starts up like a fresh power-on,
not where you left off.

Waking the display resets the 3-day countdown; the brief timer checks do
not. Total unattended battery life needs remeasurement with the
timer-assisted light-sleep mode.
