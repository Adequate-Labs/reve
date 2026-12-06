# Settings implementation plan

Working plan for making the mocked Settings screen functional. Each section is
intended to be handable to a separate implementation pass/agent. Current state:
the Settings screen is a **mockup only** — the values are plain globals in
`memory-ornament.ino` (`setBright`, `setPlayback`, `setSleep`, `setShakeWake`,
`setShakeVideo`, `setShakeSens`) and changing them does nothing.

## Shared groundwork (do first, or fold into feature 1)

- Persist the five settings in `Preferences` under a `"settings"` namespace
  (same pattern as the existing `"wifi"` namespace). Load in `setup()`,
  `put*` whenever the UI changes a value.
- Track `lastActivityMs`, reset on every button event and every shake event.
  This is the input to the auto-sleep timer.
- Decide the settings UI interaction model and keep it: tap = navigate,
  hold top = cycle/enter-edit, hold bottom = back.

## -1. Brightness (smallest, do first)

- `setBright` is 1-10; map to `gfx->setBrightness()` (0-255, already called with
  255 in `setup()`). Apply live when the value changes in the dial submenu, and
  once at startup from the persisted value.
- Persist in `Preferences` (`"settings"` namespace). This is the pilot feature:
  it establishes the persistence pattern the other five settings will follow.

## 0. Playback mode

- **Slideshow (default)**: when the current video reaches EOF, advance to the
  next video in `videos[]` (wrap around) instead of looping the same file.
  Implementation seam: `nextFrame()` already detects EOF and seeks to 0 — have
  the worker treat "wrapped" as a signal to bump `playingVideo` and reopen, or
  set a `requestedVideo`-style flag. Random vs sequential order: TODO.md
  mentions random order; pick sequential for predictability unless user prefers
  random.
- **Fade transition**: the draw path is `gfx->draw16bitRGBBitmap` of a full
  PSRAM frame. Cheap smooth option: crossfade ~8-15 frames by blending
  `pixBuf` with the incoming video's first decoded frame into a third buffer
  (`out = a*(1-t) + b*t` per pixel on RGB565 channels), drawn through the
  `ui` canvas or straight to gfx. Fading to black and back is simpler but looks
  more dated. Measure cost: a full-frame blend is ~217k pixels, feasible per
  frame on one core but budget-check against the decode pipeline.
- **Manual**: current behavior — `VIDEOS` screen picks one file, it loops
  forever. This is already implemented; the setting just disables
  auto-advance.

## 1. Auto sleep (sleep timer)

Options: 5 min / 30 min (default) / 1 hour / 1 day / Never.

- When `millis() - lastActivityMs` exceeds the configured timeout, enter deep
  sleep: `esp_deep_sleep_start()`.
- Before sleeping, shut things down cleanly:
  - stop the worker task / stop SD reads
  - put the CO5300 to sleep (display sleep command) or cut its rail via the
    AXP2101 — required for real battery savings, the panel is the biggest load
  - stop WiFi if up
- Wake sources to configure: `esp_sleep_enable_ext1_wakeup` on **GPIO0 (BOOT,
  low)** and **GPIO21 (QMI_INT2)** if shake-to-wake is enabled. Both are
  RTC-capable pins.
- Verify on hardware which AXP2101 rails stay on in deep sleep — the QMI8658
  needs to remain powered for wake-on-motion.
- On wake, `setup()` runs again from scratch (deep sleep = reset), so the boot
  path already reinitializes everything; no special resume logic needed.

## 2. Shake to wake (default on)

**Feasibility: yes, appears possible from deep sleep.** The board's QMI8658
IMU supports wake-on-motion: it can be configured to assert its INT2 pin when
acceleration exceeds a threshold, and INT2 is routed directly to **GPIO21**,
which is an RTC-capable GPIO usable as an `ext1` wake source. (INT1 goes to
the TCA9554 expander instead — use INT2.) Caveats to verify on hardware:
the IMU must stay powered during deep sleep (AXP2101 rail config), and WoM
needs the accel running at low ODR so it draws little current.

Implementation: before `esp_deep_sleep_start()`, configure QMI8658 wake-on-
motion (SensorLib `SensorQMI8658` exposes WoM / `enableINT` style APIs) mapped
to INT2, then enable ext1 wake on GPIO21.

## 3. Shake video control (Random / Next / Off)

- Poll the QMI8658 while awake (it shares the existing `Wire` bus on
  `IIC_SDA`/`IIC_SCL`, address `0x6B`). Either poll accel samples and detect a
  shake (high-pass the magnitude, trigger above threshold with a ~500 ms
  refractory period), or use the chip's motion interrupt.
- Action only applies when `screen == PLAYBACK`. **Random**: pick a different
  index than `playingVideo` and set `requestedVideo`. **Next**:
  `requestedVideo = (playingVideo + 1) % videos.size()`. **Off**: ignore.
- Guard: do NOT act on shakes while waking or shortly after
  (`millis() < ~3s` after boot, and never outside PLAYBACK), per requirement
  that wake-shakes must not switch videos.

## 4. Shake sensitivity (1-10 slider)

- Map the 1-10 value to the shake-detection threshold from feature 3 (e.g.
  higher value = lower g-threshold). Pick the mapping empirically on hardware;
  log raw accel deltas over Serial while tuning.
- UI direction: hold top on the Sensitivity row opens a radial-dial submenu.
  The user sets the value by **rotating the device** — read the QMI8658's
  gravity vector, convert the roll angle to 1-10, fill a circular arc to match.
  Hold top = confirm, hold bottom = cancel. (Mockup: `mockups/settings.html`,
  drag the dial.)
- Persist with the other settings.
