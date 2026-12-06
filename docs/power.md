# Battery and power saving

The ornament runs on a small 3.7 V rechargeable battery (1100 mAh — about
4 watt-hours, similar to a wireless earbud case). A power-management chip
on the board handles charging and can switch parts of the board off. It
can report the battery's voltage and charge level, but it cannot measure
power use directly — the numbers below were measured with a meter during
USB power.

## Battery life at a glance

| What the ornament is doing | Power used | Roughly how long the battery lasts |
| --- | --- | --- |
| Playing a video | 82 mA | ~13 hours |
| Sitting in a menu | ~50 mA | ~22 hours |
| Asleep (dark screen, wakes instantly) | 4.3 mA | ~10 days |
| Fully off | ~1 mA or less | ~5 weeks or more |

## The three power states

**Awake** — normal use. The screen and video playback use most of the
power; darker videos and lower brightness last longer.

**Asleep** — after the Auto sleep timeout (Settings → Auto sleep), the
screen switches off and the board naps. Everything behind the scenes is
still powered, so a quick tap of the BOOT button wakes it right back to
where it was.

**Fully off** — if the ornament stays asleep for 3 days, it gives up
waiting and cuts its own power completely. In this state nothing is
running, so it can sit in a drawer for weeks. The BOOT button can't wake
it here — press the PWR button (or plug in USB) to power it back on.
It starts up like a fresh power-on, not where you left off.

## Tips

- Tap BOOT to wake; don't hold it. Holding BOOT while it starts can put
  the board into update mode — the screen stays blank until you reset it.
- The PWR button always works, no matter what state the board is in.
- Wi-Fi uploads are the hungriest activity besides video; the sleep timer
  is paused while the Transfer screen is open so uploads aren't cut off.
- Long video sessions drain the battery faster than a few days of
  occasional viewing will — for everyday use, the sleep timer matters more
  than playback time.
