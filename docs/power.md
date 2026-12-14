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
| Asleep (light sleep, 500 ms button checks) | 6.2 mA from USB, no battery attached | Not yet measured |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

## Measured sleep currents

USB meter readings with no battery attached (not battery-side readings,
and not verified averages):

| Configuration | USB current |
| --- | --- |
| Fully awake polling (earlier design) | 226 mA |
| Light sleep, 20 ms button checks | 11 mA (earlier run read 56 mA; difference unexplained) |
| Light sleep, 200 ms checks | ~7 mA |
| Light sleep, 500 ms checks (current setting) | 6.2 mA |
| Light sleep, 2 s checks | 5.9 mA |
| Chip deep sleep, bottom-button wake only, peripherals unchanged | 4.0 mA |

Frequent wake/check cycles add to the light-sleep baseline. Deep sleep
saves only ~2 mA over slow light-sleep checks but loses top-button wake,
instant resume, and adds multi-second boot latency. The board offers no
route from the expander's interrupt output to an ESP32 GPIO, so periodic
checks are the only way to wake on the top button while preserving state.

**Current setting:** 500 ms checks (`TOP_CHECK_US` in `power.cpp`). The
bottom button still wakes instantly on its edge; a top-button wake needs
the press to overlap a check, i.e. a short press-and-hold rather than a
quick tap.

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (Settings → Auto sleep), the
screen turns off and playback pauses. A quick tap of either button wakes it
up — the bottom button with a quick tap, the top button with a short
press-and-hold (it is only checked every 500 ms). Shaking does not wake it.
The video worker is blocked and both processor cores enter ESP32 light
sleep, retaining memory so playback resumes instantly. The bottom button
wakes the processor directly. A timer wakes it every 500 ms to briefly
check the top button through its I/O expander, then sleep again if neither
button is pressed. The published board pin mapping does not provide an
ESP32 GPIO for the expander's interrupt output.

**Deep sleep** — if the ornament stays asleep for 3 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. Hold the top button (or
plug in USB) to power it back on — it starts up like a fresh power-on,
not where you left off.

Waking the display resets the 3-day countdown; the brief timer checks do
not. Total unattended battery life needs remeasurement with the
timer-assisted light-sleep mode.
