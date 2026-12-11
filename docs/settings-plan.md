# Settings status and implementation plan

## Implemented: brightness and shake-sensitivity dials

The sketch owns settings screens, previews, and persistence in `Preferences`
(the ESP32's flash key-value store):

- Brightness uses integer key `settings/brightness`, range 1-10. It is applied
  at startup and previewed live while editing; cancel restores saved brightness.
- Shake sensitivity uses `settings/shakeSens`, range 1-10, default 5, shown
  as the "Sensitivity" dial row. Saving pushes the value to the motion
  module via `motionSetSensitivity()` and it scales both awake shake
  detection and the shake-to-wake verifier (see feature 4).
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
- When `millis() - lastActivityMs` exceeds the timeout: `gfx->displayOff()`
  (CO5300 DISPOFF + SLPIN), then `powerSleep()` in `power.cpp`:
  `transferShutdown()` (server stop + WiFi off), `videoStop()` (worker exits
  on its next loop, closes the file, `SD_MMC.end()`), then
  `esp_deep_sleep_start()` (chip sleep; "deep sleep" in user docs means the
  escalated full power-off below).
- Panel rails stay ON in sleep. Disabling the ALDO/BLDO display rails was
  tested and RAISED draw (~4.3 → ~7.4 mA) — powered MCU/I2C lines feed the
  half-dead chips and can't be isolated. VCC3V3 peripherals (SD, codec)
  set the ~4.3 mA floor.
- Wake sources: `ext1` on GPIO0 (BOOT, low) plus GPIO21 when shake-to-wake
  is armed (see feature 2). A wake is a reset; `setup()` reinitializes
  everything — no resume logic.

### Escalation to "deep sleep" (full power off)

Sleep also arms `esp_sleep_enable_timer_wakeup` for 3 days
(`ESCALATE_US` in `power.cpp`); wake sources fire together, whichever first.

- `powerCheckEscalation()` runs at the top of `setup()`, before any
  peripheral init. On `ESP_SLEEP_WAKEUP_TIMER` it brings up `Wire` + the
  AXP2101 (XPowersLib) and calls `PMU.shutdown()` — all power channels off,
  display never initializes. From there only the PWR button (or USB insert)
  powers the board on: a cold boot.
- Fallback if `PMU.begin()` fails: it re-enters deep sleep (better than
  staying awake).

### Still open

- Verify on hardware which AXP2101 rails stay on in deep sleep — the QMI8658
  needs to remain powered for wake-on-motion.
- Escalation delay is a fixed 3-day constant; could become a setting later.
- Measured on USB power meter: video 82 mA, menu ~50 mA, sleep 4.3 mA,
  deep sleep (full off) 1.2 mA (meter floor) → ~13 h playback, ~10.5 days
  asleep, ~38 days off on 1100 mAh. See [power.md](power.md).

## Implemented: shake to wake — re-enabled with stroke-based verification

**Re-enabled:** `powerSleep(setShakeWake == 1)` arms WoM when the
"Shake wake" row (`settings/wake`, default On) is enabled. The earlier
"deviation over threshold" verification was too fragile (small bumps
passed), so `motionVerifyShake()` now gates on *travel*: it high-passes
the accel to remove gravity, integrates to velocity and position (leaky
integrators kill drift), and counts a **stroke** each time an axis's
velocity reverses after enough travel — scaled by the sensitivity dial
(1 → 6 cm, 10 → 2 cm, default ~4.2 cm). Wake requires ≥ 4 strokes inside
a rolling 2 s window — a magic-8-ball shake. Bumps, set-downs, and single
waves can't produce that. Sampling window is 6 s; a failed check re-arms
WoM and re-sleeps.

The design: `settings/wake` (0/1). When On,
`powerSleep(true)` calls `motionArmWakeOnMotion()` before chip sleep:
SensorLib `configWakeOnMotion()` resets the QMI8658 into WoM mode (accel at
low-power 128 Hz) on **INT2**, which is routed to RTC-capable **GPIO21**;
the WoM threshold comes from the shake-sensitivity mapping (feature 4).
GPIO21 joins GPIO0 in the `ext1` wake mask under `ESP_EXT1_WAKEUP_ANY_LOW`
(the WoM interrupt idles high and drives low on motion, matching BOOT's
low-on-press level). If arming fails or the setting is Off, only the button
wake and escalation timer are armed. (INT1 goes to the TCA9554 expander —
INT2 must be used.)

**WoM is a coarse trigger, not a gate.** Its threshold register is one byte
(max 255 mg) with no duration concept, so any bump wakes the chip. The real
filter is `powerVerifyMotionWake()`, run early in `setup()` before the
display initializes: on a GPIO21 ext1 wake it re-inits the accelerometer
and demands the stroke-based reciprocating shake described above via
`motionVerifyShake()`. A bump produces no qualifying strokes, so the chip
re-arms WoM and drops back into deep sleep within ~6 s — the screen never
comes on. The user-facing contract: keep shaking until the screen lights;
the ~1 s boot means the verifier mostly sees the tail of a shake.

**Wake-storm guard:** consecutive unverified motion wakes are counted in
RTC memory (`motionWakeFails`, survives deep sleep). After 5 in a row —
e.g. a stuck INT2 wake-looping the chip — WoM stops being armed so the
loop can't drain the battery; the BOOT button always still wakes. Any
verified shake or button wake resets the count.

### Still open

- Verify on hardware that the IMU stays powered during chip sleep (AXP2101
  rail config) so wake-on-motion actually fires.

## Implemented: shake video control (Random / Next / Off)

`settings/shakeVideo`, "Shake to play" row (Random default). Each fired
`motionShakeDetected()` during PLAYBACK switches videos:
**Next** picks `videoCurrent() + 1`, **Random** picks a different index —
both via `videoSelect()` (guarded by `videoCanSelect()`). **Off** ignores.
Shakes never switch videos outside PLAYBACK or within 3 s of boot, so a
wake-shake can't change the video.

## Implemented: shake sensitivity threshold

`motionSetSensitivity(1..10)` looks the saved dial value up in three
tables (`SENS_MG` / `SENS_MS` / `SENS_MM` in `motion.cpp`) so the old
most-sensitive feel sits at the midpoint (5) with headroom above:
deviation threshold (5 → 80 mg, 1 → 800 mg), over-threshold hold
(same values in ms), and wake-verifier stroke travel (5 → 2 cm,
1 → 10 cm):

- **Awake shake detection** (`motionShakeDetected()`): polls the
  accelerometer each loop, tracks a slow-moving average magnitude, and
  fires only when the deviation stays over threshold for the full hold
  duration (500 ms refractory), so single jolts and knee bounces don't
  count. The
  sketch treats a fired shake as activity (`lastActivityMs` reset) — it
  does not switch videos; that is feature 3, still open.
- **Wake-on-motion arming**: clamped to 255 mg — `configWakeOnMotion()`
  takes a single threshold byte, so WoM is always "any real motion wakes"
  regardless of the dial; sensitivity only shapes the awake detector.

Tune the mapping on hardware if shakes feel too twitchy or too dead;
`Serial` logging of `dev` is the way to calibrate.
