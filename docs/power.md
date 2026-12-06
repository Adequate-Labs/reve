# Power modes and battery life

Battery: single-cell 3.7 V, 1100 mAh (~4.1 Wh) on the AXP2101's battery
connector. The AXP2101 handles charging, power-path, and per-rail switching;
it reports voltages and charge status but **no current** — there is no
onboard way to measure power draw.

## Measured draw

Measured with a USB power meter on VBUS (~5 V). Treat the numbers as close
to what the battery would supply; exact battery-line current differs by the
PMU's conversion losses.

| State | Draw | Estimated runtime on 1100 mAh |
| --- | --- | --- |
| Playing video | 82 mA | ~13 hours |
| Menu idle | ~50 mA | ~22 hours |
| Deep sleep | 4.3 mA | ~10.5 days |
| Full PMU shutdown | 1.2 mA | ~38 days (at the meter's floor — real value likely lower, i.e. longer) |

## Power modes

| Mode | What it is | Wake sources |
| --- | --- | --- |
| Awake | Normal operation | — |
| Deep sleep | `esp_deep_sleep_start()`; only the ESP32-S3 RTC domain runs. All peripherals retain whatever their AXP2101 rails supply — the measured 4.3 mA is almost entirely leftover peripheral rails (audio, SD, touch), since the MCU alone is ~10 µA. | BOOT button (ext1, GPIO0 low), escalation timer, shake (planned: QMI8658 INT2 on GPIO21) |
| Full shutdown | `PMU.shutdown()` — every AXP2101 channel off, only the PMU's VRTC alive. The MCU is unpowered. | PWR button or USB insert only |

### Auto sleep flow

Idle timeout (Auto sleep setting) → `gfx->displayOff()` + `powerSleep()`:
WiFi/server stopped, video worker closes the file and unmounts SD, then
deep sleep with ext1 wake on GPIO0 and a 3-day RTC timer. If the timer
fires first, the brief boot detects `ESP_SLEEP_WAKEUP_TIMER` early in
`setup()` and calls `PMU.shutdown()` — see `power.cpp` and
[the settings plan](settings-plan.md).

### Hardware notes

- GPIO0 is the download strap: *holding* BOOT across a wake reset can drop
  the board into flashing mode (blank screen). Tap to wake, don't hold.
- PWR button lives in the AXP2101 power path, not on a GPIO; it always
  powers the board on from full shutdown.
- Wake from deep sleep is a reset — `setup()` runs from scratch; there is
  no resume path.

### Headroom

Deep-sleep draw could drop below 4.3 mA by disabling unused AXP2101 rails
before sleeping. Any rail needed by a wake source must stay on — the
QMI8658 needs power for wake-on-motion (~26 µA, negligible).
