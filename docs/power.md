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
| Asleep (light sleep, 300 ms button checks) | 5.1 mA | ~9 days |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

## Measured sleep currents

USB meter readings with no battery attached (not battery-side readings,
and not verified averages):

| Configuration | USB current |
| --- | --- |
| Fully awake polling (earlier design) | 226 mA |
| Light sleep, 20 ms button checks | 11 mA (earlier run read 56 mA; difference unexplained) |
| Light sleep, 200 ms checks | ~7 mA |
| Light sleep, 500 ms checks | 6.2 mA |
| Light sleep, 2 s checks | 5.9 mA |
| Light sleep, 300 ms checks | 6.4 mA |
| Light sleep, 300 ms checks, touch chip asleep, motion sensor off | 5.1 mA |

Note on the power chip (AXP2101): register changes persist for as long as
it has any power — including the battery. Unplugging USB alone does not
reset it; only removing both USB and battery restores defaults. An
experiment switching off unused outputs and all PMU interrupts read
~13 mA in light sleep (worse, not better) and froze the fuel gauge until
a full power cycle. The Open question below relates: serial-logged reads
are the way to investigate, not blind register writes.
| Chip deep sleep, bottom-button wake only, peripherals unchanged | 4.0 mA |

Frequent wake/check cycles add to the light-sleep baseline. Deep sleep
saves only ~2 mA over slow light-sleep checks but loses top-button wake,
instant resume, and adds multi-second boot latency. The board offers no
route from the expander's interrupt output to an ESP32 GPIO, so periodic
checks are the only way to wake on the top button while preserving state.

**Current setting:** 300 ms checks (`TOP_CHECK_US` in `sleep.cpp`). The
bottom button still wakes instantly on its edge; a top-button wake needs
the press to overlap a check, i.e. a short press-and-hold rather than a
quick tap.

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (Settings → Auto sleep), the
screen turns off and playback pauses. The `sleep` module owns this whole
cycle: it tracks idle time (`sleepActivity`/`sleepPoll`), suspends each
subsystem through registered adapters (display, transfer, video — resumed
in reverse), then enters light sleep. A quick tap of either button wakes it
up — the bottom button with a quick tap, the top button with a short
press-and-hold (it is only checked every 300 ms). Shaking does not wake it.
The video worker is blocked and both processor cores enter ESP32 light
sleep, retaining memory so playback resumes instantly. The bottom button
wakes the processor directly. A timer wakes it every 300 ms to briefly
check the top button through its I/O expander, then sleep again if neither
button is pressed. The published board pin mapping does not provide an
ESP32 GPIO for the expander's interrupt output. The motion sensor is
switched off while asleep (shaking does not wake it anyway), and the
unused touch controller is put to sleep once at boot.

**Deep sleep** — if the ornament stays asleep for 3 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. Hold the top button (or
plug in USB) to power it back on — it starts up like a fresh power-on,
not where you left off.

Waking the display resets the 3-day countdown; the brief timer checks do
not. Total unattended battery life needs remeasurement with the
timer-assisted light-sleep mode.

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

If the top button still fails after these fixes: serial-log the
`expanderRead()` result during a wake attempt, and re-measure the light-
sleep current at 300 ms (last figures: 6.2 mA @ 500 ms, ~7 mA @ 200 ms).
A dead USB-serial port is not conclusive — the port can enumerate while
the ESP32 is off.
