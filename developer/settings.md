# Settings and motion

User-facing options and interaction: [Controls and settings](../docs/controls.md). Drawing specification: [UI style](ui-style.md).

## Ownership and persistence

`memory-ornament.ino` owns settings screens, edit previews, and persistence through `Preferences` (the ESP32 flash key-value store). Confirmed edits are applied live and loaded at startup. The motion, video, and sleep modules receive values through their public interfaces; they do not own settings storage.

| Key in `settings` namespace | Values | Applied through |
| --- | --- | --- |
| `brightness` | 1–10 | `applyBrightness()`, mapped to panel brightness 26–255 |
| `playback` | 0 Slideshow, 1 Manual; default 0 | `videoSlideshow()` |
| `sleep` | Index 0–8 into `SLEEP_OPTS` / `SLEEP_MS`; default 5 (30 min) | `sleepSetTimeoutMs()` |
| `shakeVideo` | 0 Random, 1 Next, 2 Off; default 0 | Sketch selection policy |
| `shakeSens` | 1–10; default 5 | `motionSetSensitivity()` |

The sleep indices represent 30 sec, 1 min, 2 min, 5 min, 15 min, 30 min, 1 hour, 1 day, Never. Preserve the startup migrations: `sleepV=2` marks the current index mapping, and `brightV=2` marks the visible-brightness migration. On the brightness migration path the sketch sets brightness to 5; later boots respect the saved value.

Dial editors start at the saved value. Top taps increment and wrap; top hold saves; bottom tap cancels. Brightness previews immediately and cancellation restores the saved brightness. Enum submenus save only when confirmed. Button timing and screen policy are separate; see [UI style](ui-style.md).

## Motion

`motion.cpp` owns QMI8658 setup and sampling; only its implementation includes SensorLib. Call `motionSetup()` after `buttonsSetup()` has initialized `Wire`. The module does not know about screens, buttons, or Preferences.

`motionSetSensitivity(1..10)` selects deviation and duration thresholds from `SENS_MG` / `SENS_MS`. Detection compares acceleration magnitude with a slow-moving average. A shake must remain above threshold for the required duration, has a 500 ms refractory period, and rearms only after a below-threshold sample. Suspend/resume disables and restarts the sensor around sleep.

The sketch treats detected shakes as activity even if shake selection is Off. Selection is restricted to PLAYBACK, more than three seconds after boot, with at least two items, `videoCanSelect()`, and a 1500 ms switch cooldown. Random selects a different catalog index; Next wraps sequentially. Shaking does not wake the device.
