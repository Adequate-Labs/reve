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
| Asleep (dark screen, inputs polled) | Needs remeasurement | Not yet measured |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (Settings → Auto sleep), the
screen turns off and playback pauses. A quick tap of either button wakes it
up. With Shake wake enabled, the same shake detector and sensitivity used
by Shake to play wakes it too: no separate verification or failed-wake limit.
Input polling continues every 5 ms; the processor does not enter chip sleep.
This supports the top button through its I/O expander and avoids the motion
sensor's limited hardware wake threshold. The previous 4.3 mA sleep
measurement does not apply to this mode; battery life needs remeasurement.

**Deep sleep** — if the ornament stays asleep for 3 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. Hold the top button (or
plug in USB) to power it back on — it starts up like a fresh power-on,
not where you left off.

Any wake resets the 3-day countdown. Total unattended battery life needs
remeasurement with the polled auto-sleep mode.
