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
| Asleep (dark screen, wakes instantly) | 4.3 mA | ~10 days |
| Deep sleep (fully off) | ~1 mA or less | ~5 weeks or more |

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (Settings → Auto sleep), the
system goes into sleep mode. A quick tap of the bottom button wakes it up.

**Deep sleep** — if the ornament stays asleep for 8 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. Hold the top button (or
plug in USB) to power it back on — it starts up like a fresh power-on,
not where you left off.

Left untouched, a full charge lasts roughly 2.5 weeks: about 8 days
asleep plus about 9–10 more fully off. The longer it spends awake or
asleep before the 8-day cutoff, the less is left for the deep-sleep
phase — frequent use shortens total shelf time but each wake resets
the 8-day countdown.
