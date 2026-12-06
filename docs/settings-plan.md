# Settings status and implementation plan

## Implemented: brightness and shake-sensitivity dials

The sketch owns settings screens, previews, and persistence in `Preferences`
(the ESP32's flash key-value store):

- Brightness uses integer key `settings/brightness`, range 1-10. It is applied
  at startup and previewed live while editing; cancel restores saved brightness.
- Shake sensitivity uses `settings/shakeSens`, range 1-10, default 5. Its preview
  never changes brightness. Shake detection and threshold mapping are not yet implemented.
- Both dials open with a temporary value of **5**, not the saved value. Rotation
  edits only the preview; hold top to save, hold bottom to cancel.
- Rotate in the display plane, clockwise to increase, one level per 20 degrees.
  Hold roughly upright: flat orientation or strong acceleration pauses adjustment
  and re-anchors at the current preview value. Adjustment is accelerometer-only;
  button holds still exit the dial.

`motion.cpp` / `motion.h` own QMI8658 setup and rotation tracking; only the
implementation includes SensorLib. Call `motionSetup()` after button setup has
initialized `Wire`. Call `motionPollDial(active, value)` every loop: inactive
resets the anchor; active polls at most every 40 ms and returns true when it
changes the 1-10 value. The module knows nothing about screens, buttons,
brightness, or Preferences; the sketch applies previews and redraws.

## Remaining work

The sections below are implementation ideas, not completed behavior. Verify code
and relevant [decision records](adr/) before implementing remaining settings.

## Shared groundwork for remaining settings

- Reuse the `Preferences` `"settings"` namespace established by the dials.
  Load saved values in `setup()` and persist confirmed changes.
- Track `lastActivityMs`, reset on every button event and every shake event.
  This is the input to the auto-sleep timer.
- Decide the settings UI interaction model and keep it: tap = navigate,
  hold top = cycle/enter-edit, hold bottom = back.

## Implemented: playback mode

Integer key `settings/playback`, 0 = Slideshow (default), 1 = Manual. Saved
when the option submenu confirms; applied live and loaded at startup. The
sketch pushes it to the video module via `videoSlideshow(bool)`; `video.cpp`
owns the flag.

- **Slideshow**: the core-0 worker detects EOF via `nextFrame()`'s new
  `hitEof` out-param (it already seeked to 0 to loop). On wrap it discards the
  frame it just read, bumps `playingVideo` sequentially (wraps around), opens
  the next file, and refills the slot from there.
- **Manual**: previous behavior — the file loops forever.
- Picking a video on the VIDEOS screen does not change the mode.
- **Crossfade**: every switch (slideshow advance and manual select) blends
  the last drawn frame into the new video's first decoded frame over 12
  draws (~40 ms each, paced by the frame push). Core 0 pre-blends the next
  step into a double-buffered `blendBuf` while core 1 draws the current
  one; the blend uses packed RGB565 math (red+blue share one multiply).
  `videoPoll` keeps the last displayed frame by
  swapping `pixBuf[cur]` with `lastBuf` after each draw (zero-copy); the
  worker's `beginTransition()` resets the pipeline and, while `fading`, only
  fills slot 0 — its first decoded frame is the blend target. A `blendBuf`
  scratch buffer in PSRAM holds each blended frame.
- Random playback order remains an open TODO; sequential was picked for
  predictability.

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

## 4. Shake sensitivity threshold (dial already implemented)

- Map the saved 1-10 value to the shake-detection threshold from feature 3 (e.g.
  higher value = lower g-threshold). Pick the mapping empirically on hardware;
  log raw accel deltas over Serial while tuning.
