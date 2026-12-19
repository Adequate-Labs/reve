# Settings status and implementation plan

## Implemented: brightness and shake-sensitivity dials

The sketch owns settings screens, previews, and persistence in `Preferences`
(the ESP32's flash key-value store):

- Brightness uses integer key `settings/brightness`, range 1-10. It is applied
  at startup and previewed live while editing; cancel restores saved brightness.
- Shake sensitivity uses `settings/shakeSens`, range 1-10, default 5, shown
  as the "Sensitivity" dial row. Saving pushes the value to the motion
  module via `motionSetSensitivity()` and it scales awake shake detection
  for Shake to play. It does not control waking.
- Both dials open at the saved value. Top taps nudge the preview -1 and
  bottom taps +1, clamped to 1-10; hold top to save, hold
  bottom to cancel.

`motion.cpp` / `motion.h` own QMI8658 setup; only the implementation includes
SensorLib. Call `motionSetup()` after button setup has initialized `Wire`. The
module knows nothing about screens, buttons, brightness, or Preferences.

## Remaining work

The sections below are implementation ideas, not completed behavior. Verify code
and relevant [decision records](adr/) before implementing remaining settings.

## Shared groundwork for remaining settings

- Reuse the `Preferences` `"settings"` namespace established by the dials.
  Load saved values in `setup()` and persist confirmed changes.
- The `sleep` module tracks the activity clock (`sleepActivity()`); the
  sketch calls it on every button event and every shake event. This is
  the input to the auto-sleep timer.
- Settings UI interaction model (settled): top tap = up, bottom tap =
  down/adjust +1, hold top = select/enter-edit, hold bottom = back.

## Implemented: playback mode

Integer key `settings/playback`, 0 = Slideshow (default), 1 = Manual. Saved
when the option submenu confirms; applied live and loaded at startup. The
sketch pushes it to the video module via `videoSlideshow(bool)`; `video.cpp`
owns the flag.

- **Slideshow**: the core-0 worker detects EOF via `nextFrame()`'s new
  `hitEof` out-param (it already seeked to 0 to loop). On wrap it discards the
  frame it just read, bumps `playingVideo` sequentially (wraps around), opens
  the next file, and refills the slot from there.
- **Manual**: videos loop forever; photos stay on screen until another selection or shake.
- Photos share the video catalog and shake-to-play controls. In Slideshow mode each photo stays visible for 15 seconds after its fade, then advances sequentially. Time in menus, transfer, or sleep does not count.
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
as `settings/sleep` (index into `SLEEP_OPTS`/`SLEEP_MS`). The sketch pushes
the chosen timeout to the sleep module via `sleepSetTimeoutMs()` at startup
and when the option submenu saves.

- The activity clock resets on every debounced button change and every
  detected shake (`sleepActivity()`), and is held fresh while
  `screen == TRANSFER` so uploads are never interrupted.
- On timeout, `sleepPoll()` runs the registered suspend adapters in
  order: display off, `transferShutdown()`, then `videoPause()` to wait
  for the worker to finish its current operation and block. If the worker
  does not acknowledge within 500 ms, sleep is cancelled rather than
  sleeping during an SD operation.
- `sleepPoll()` uses ESP32 light sleep, retaining RAM and playback state.
  GPIO0 wakes it directly on a bottom-button press. A 300 ms timer
  (`TOP_CHECK_US` in `sleep.cpp`) briefly wakes the processor to read the top button on
  the TCA9554 expander; if no button is pressed, it sleeps again. The
  published board pin mapping has no expander interrupt routed to an
  ESP32 GPIO, so periodic checks are required — a top wake is a short
  press-and-hold, not a quick tap. 300 ms was chosen from measured
  currents: 20 ms → 11 mA, 200 ms → ~7 mA, 2 s → 5.9 mA, chip deep
  sleep → 4.0 mA (see [power.md](power.md)).
- No motion is sampled and shaking cannot wake the device. On wake, timer
  and GPIO wake sources are disabled and the resume adapters run in reverse
  (`videoResume()` releases the worker, then the display relights).
  A sleep API failure is logged and returns to the UI, not an awake polling loop.
- Either button wakes the display. The wake press is consumed until release
  so it does not also navigate a menu. Playback and the current screen resume
  without a reboot; any wake resets the activity clock.
- Panel rails stay on. Previous chip-sleep current and battery-life estimates
  no longer apply; remeasure this mode. See [power.md](power.md).

### Escalation to "deep sleep" (full power off)

After 3 days continuously asleep (`ESCALATE_MS` in `sleep.cpp`), run each
registered `stop()` hook (video stops its worker and releases the SD card)
and shut down the AXP2101 via `powerShutdown()`. Only a hold of the top PWR button
(or USB insert) powers the board on again. If shutdown fails, fall back to
ESP32 deep sleep with no button or motion wake sources.

## Implemented: shake video control (Random / Next / Off)

`settings/shakeVideo`, "Shake to play" row (Random default). Each fired
`motionShakeDetected()` during PLAYBACK switches videos:
**Next** picks `videoCurrent() + 1`, **Random** picks a different index —
both via `videoSelect()` (guarded by `videoCanSelect()`). **Off** ignores.
Shakes never switch videos outside PLAYBACK or within 3 s of boot.

## Implemented: shake sensitivity threshold

`motionSetSensitivity(1..10)` looks the saved dial value up in two
tables (`SENS_MG` / `SENS_MS` in `motion.cpp`) so the old
most-sensitive feel sits at the midpoint (5) with headroom above:
deviation threshold (5 → 80 mg, 1 → 800 mg) and over-threshold hold
(same values in ms). Shake to play uses these values:

- **Awake shake detection** (`motionShakeDetected()`): polls the
  accelerometer each loop, tracks a slow-moving average magnitude, and
  fires only when the deviation stays over threshold for the full hold
  duration (500 ms refractory), so single jolts and knee bounces don't
  count. After firing it stays disarmed until a sample reads below
  threshold, so one continuous shake can't fire twice even when the
  oscillation outlasts the refractory. The sketch treats a fired shake as activity (`sleepActivity()`
  reset) and applies the Shake to play setting during playback.

Tune the mapping on hardware if shakes feel too twitchy or too dead;
`Serial` logging of `dev` is the way to calibrate.
