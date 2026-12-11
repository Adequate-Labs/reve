# Settings status and implementation plan

## Implemented: brightness and shake-sensitivity dials

The sketch owns settings screens, previews, and persistence in `Preferences`
(the ESP32's flash key-value store):

- Brightness uses integer key `settings/brightness`, range 1-10. It is applied
  at startup and previewed live while editing; cancel restores saved brightness.
- Shake sensitivity uses `settings/shakeSens`, range 1-10, default 5, shown
  as the "Sensitivity" dial row. Saving pushes the value to the motion
  module via `motionSetSensitivity()` and it scales both awake shake
  detection and shake-to-wake through the same detector.
- Both dials open at the saved value. Top taps cycle the preview +1,
  wrapping from 10 back to 1 (bottom taps do nothing); hold top to save,
  hold bottom to cancel.

`motion.cpp` / `motion.h` own QMI8658 setup; only the implementation includes
SensorLib. Call `motionSetup()` after button setup has initialized `Wire`. The
module knows nothing about screens, buttons, brightness, or Preferences.

## Remaining work

The sections below are implementation ideas, not completed behavior. Verify code
and relevant [decision records](adr/) before implementing remaining settings.

## Shared groundwork for remaining settings

- Reuse the `Preferences` `"settings"` namespace established by the dials.
  Load saved values in `setup()` and persist confirmed changes.
- Track `lastActivityMs`, reset on every button event and every shake event.
  This is the input to the auto-sleep timer.
- Settings UI interaction model (settled): top tap = navigate down/cycle
  value, hold top = select/enter-edit, bottom tap = back.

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

## Implemented: auto sleep (sleep timer)

Options: 30 sec / 5 min / 30 min (default) / 1 hour / 1 day / Never, persisted
as `settings/sleep` (index into `SLEEP_OPTS`/`SLEEP_MS`).

- `lastActivityMs` resets on every debounced button change and every
  detected shake, and is held fresh while `screen == TRANSFER` so uploads
  are never interrupted.
- On timeout the sketch pauses the video worker through its existing
  pause callback, turns the display off, and calls `powerSleep()`.
- `powerSleep()` stops Wi-Fi and polls both buttons and the shared shake
  detector every 5 ms. The processor and accelerometer remain active;
  this is screen-off auto-sleep, not ESP32 chip sleep.
- Either button wakes the display. The wake press is consumed until release
  so it does not also navigate a menu. Playback and the current screen resume
  without a reboot; any wake resets `lastActivityMs`.
- Panel rails stay on. Previous chip-sleep current and battery-life estimates
  no longer apply; remeasure this mode. See [power.md](power.md).

### Escalation to "deep sleep" (full power off)

After 3 days continuously asleep (`ESCALATE_MS` in `power.cpp`), stop the
video worker and shut down the AXP2101. Only a hold of the top PWR button
(or USB insert) powers the board on again. If shutdown fails, fall back to
ESP32 deep sleep with no button or motion wake sources.

## Implemented: shake to wake — shared shake detector

`settings/wake` (0/1, default On) controls whether a detected shake wakes
the display. Auto-sleep calls the same `motionShakeDetected()` function
as Shake to play, with the same sensitivity, threshold, duration, and
500 ms refractory period. There is no separate wake verifier, stroke
count, hardware threshold clamp, or failed-wake counter. Motion sampling
continues while asleep even when Shake wake is Off, but cannot wake the
screen in that setting.

The QMI8658 hardware wake mode cannot match the shared detector: its
threshold is limited to 255 mg and it has no matching duration check.
Polling also supports the top button on the TCA9554 expander.

## Implemented: shake video control (Random / Next / Off)

`settings/shakeVideo`, "Shake to play" row (Random default). Each fired
`motionShakeDetected()` during PLAYBACK switches videos:
**Next** picks `videoCurrent() + 1`, **Random** picks a different index —
both via `videoSelect()` (guarded by `videoCanSelect()`). **Off** ignores.
Shakes never switch videos outside PLAYBACK or within 3 s of boot, so a
wake-shake can't change the video.

## Implemented: shake sensitivity threshold

`motionSetSensitivity(1..10)` looks the saved dial value up in two
tables (`SENS_MG` / `SENS_MS` in `motion.cpp`) so the old
most-sensitive feel sits at the midpoint (5) with headroom above:
deviation threshold (5 → 80 mg, 1 → 800 mg) and over-threshold hold
(same values in ms). Both wake and playback use these values:

- **Awake shake detection** (`motionShakeDetected()`): polls the
  accelerometer each loop, tracks a slow-moving average magnitude, and
  fires only when the deviation stays over threshold for the full hold
  duration (500 ms refractory), so single jolts and knee bounces don't
  count. The sketch treats a fired shake as activity (`lastActivityMs`
  reset) and applies the Shake to play setting during playback.
- **Shake to wake** uses this same detector without additional checks.

Tune the mapping on hardware if shakes feel too twitchy or too dead;
`Serial` logging of `dev` is the way to calibrate.
