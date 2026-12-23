# Power, charging, and storage

The ornament runs from USB or its 3.7 V rechargeable battery. Connect USB to charge. Menu screens show a battery percentage, or **Charging** while the device reports charging; the indicator is not shown during playback.

## Power states

```mermaid
stateDiagram-v2
    Awake --> Asleep : idle timeout
    Awake --> Powered down : hold PWR
    Asleep --> Awake : tap BOOT or hold PWR
    Asleep --> Powered down : 1 day
    Powered down --> Awake : tap PWR or connect USB
```

| State | What happens | How to resume |
| --- | --- | --- |
| **Awake** | Normal playback or menu use. | Already running. |
| **Asleep** | Auto sleep turns the display off and pauses playback, preserving your place. | Tap bottom **BOOT**, or briefly press and hold top **PWR**. |
| **Powered down** | After one day continuously asleep, the device shuts the board down. This is also called “deep sleep” in firmware logs. | Tap top **PWR** or connect USB. It starts with a fresh boot. |

Choose the idle timeout in **Settings → Auto sleep**; the default is 2 minutes. Buttons and detected shakes reset the timer. Playback alone does not keep the device awake. Wi-Fi Upload prevents auto sleep while that screen is open, so leave it when finished.

Shaking cannot wake the device. A quick top-button tap can be missed during sleep; use a brief press-and-hold or tap bottom instead. Release top once awake, since a prolonged hold can trigger hardware power-off. If top does not wake the display, try bottom.

Waking the display resets the one-day shutdown countdown. There is no immediate storage/shutdown menu action. From playback, a prolonged top-button hold can power the board off in hardware; do not do this during an upload or other SD-card operation.

## Expected battery life

For the installed **1100 mAh** battery:

| State | Measured battery current | Estimated time from full |
| --- | --- | --- |
| Running | 100 mA | About 11 hours |
| Asleep | 4.65–5 mA | About 9–10 days |
| Powered down | 0.19 mA | About 8 months |

These estimates divide nominal battery capacity by measured current; they are not guaranteed runtimes or safe storage intervals. Battery age, temperature, self-discharge, brightness, and content affect actual life. Darker content and lower brightness reduce display power use. Because normal sleep escalates to shutdown after one day, the asleep estimate describes that state alone, not the full automatic sleep/shutdown sequence.

## Store between uses

Powered down does **not** mean zero battery drain. Do not leave the connected battery uncharged between holiday seasons.

- Power down before storage rather than leaving the device awake or in Wi-Fi Upload.
- Store around half charged in a cool, dry place.
- Check and recharge every **1–2 months** while the battery remains connected.
- Avoid prolonged empty-battery storage: over-discharge can permanently damage a rechargeable lithium battery. Battery protection, if fitted, does not make indefinite storage safe.

At the measured shutdown drain, even a half-charged battery could be depleted in roughly four months, before accounting for self-discharge and reduced usable capacity.
