# AGENTS.md

Handoff notes for the next agent working on this project.

## What this is

`memory-ornament` — an Arduino sketch for the Waveshare **ESP32-S3-Touch-AMOLED-1.75** (466×466 round AMOLED, QSPI CO5300 display). It plays the first `.avi` found on the SD card in a loop. Video must be **MJPEG AVI** — see `docs/video-player.md` for the full architecture (dual-core decode pipeline) and the ffmpeg conversion recipe. `docs/TODO.md` has the planned feature list.

## Build environment

- Arduino IDE, board "ESP32S3 Dev Module" for the Waveshare board.
- Libraries come from Waveshare's bundle — copy `ESP32-S3-Touch-AMOLED-1.75-main/examples/arduino/libraries/*` into the Arduino `libraries/` folder. That folder also contains `Mylibrary/pin_config.h` (all board pins) and `lv_conf.h` (must sit next to `lvgl/`).
- Extra dependency to install via Library Manager: **JPEGDEC** (Larry Bank).
- **Required IDE setting**: `Tools → PSRAM → OPI PSRAM`. Without it, frame buffer allocation fails silently-ish (prints to Serial).
- **lv_conf.h edits already applied** (keep them): `LV_MEM_CUSTOM 1`, `LV_USE_SJPG 1`. Note: the current sketch does not actually use LVGL for drawing anymore — video is drawn straight through Arduino_GFX. LVGL will matter again for the UI features in TODO.md.
- Serial monitor at 115200 — the sketch prints which stage failed and per-frame timings.
- Verified command-line build (PowerShell): `& 'arduino-cli' compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=huge_app --libraries 'Arduino/libraries' '.'`.

## Conventions / gotchas

- **Sketch folder rule**: only `.ino`/`.h`/`.cpp` belonging to the sketch may live in `memory-ornament/` — the Arduino IDE validates every file there (this is why the Waveshare repo folder and the test videos should stay outside it).
- The video pipeline: scan bytes for `FF D8`…`FF D9` markers (no real AVI parsing), JPEGDEC decodes on both cores into PSRAM pixel buffers, `gfx->draw16bitRGBBitmap` pushes the whole frame. Pixel format is `RGB565_LITTLE_ENDIAN` — if colors ever look swapped, that's the flag.
- Slot handoff between cores uses `volatile` flags, not mutexes — keep it that way unless adding real synchronization.
- User preference: **simple English, terms explained on first use, minimal code** — this is a learning project being built incrementally.
- In the intended orientation, top is PWR and bottom is BOOT. PWR reads high on TCA9554 address `0x20`, input register 0, bit 4; configure bit 4 as input in register 3 and non-inverted in register 2. BOOT reads low on GPIO0. I2C uses `IIC_SDA` / `IIC_SCL` from `pin_config.h`.
- Menu controls: top press opens; top/bottom taps move up/down; hold top for 700 ms to select; hold bottom for 700 ms to go back. Release PWR after the action; its hardware long-hold power-off behavior still applies. Videos shows a vertical carousel with rounded cards, first-frame previews, and filenames; Settings is a placeholder. Transfer starts Wi-Fi station mode (creds from `Preferences`, set via Improv on the flasher page) and serves an upload page at `http://<ip>` / `ornament.local`; playback + SD reads pause while that screen is open.
- Video discovery scans `/` and `/video` for `.avi` files at startup. Previews are 80×80 center crops cached in PSRAM (12,800 bytes each). Video switching is requested by the UI and performed by the worker, which resets both frame slots and the SD read buffer before acknowledging the request.
- Keep button polling active while waiting for video frames, including when SD/video setup fails.
- Brightness persists as an integer at `settings/brightness` in Preferences. Its dial also reads the QMI8658 through SensorLib: rotation in the display plane changes one level per 20 degrees, clockwise to increase. Opening the dial immediately previews a temporary value of 5. Rotation edits only that preview; hold top to save it to Preferences, or hold bottom to cancel and restore the saved brightness. Re-anchoring uses the current preview value. Hold the display roughly upright; flat orientation and strong acceleration pause/re-anchor adjustment. Brightness adjustment is accelerometer-only; button holds still exit its dial.
- Shake sensitivity shares the brightness dial controls (start at 5, rotation-only, top hold saves, bottom hold cancels) and persists as an integer at `settings/shakeSens`, default 5, range 1-10. Its preview never changes display brightness. Shake detection/threshold behavior is not implemented yet.
- Commit work in logical chunks as you go (not retroactively) using conventional commit prefixes (`feat:`, `fix:`, `docs:`, `chore:`, `refactor:`).

## Files

- `memory-ornament.ino` — the sketch (all logic lives here, single file)
- `flasher/` — ESP Web Tools page (`index.html`, `manifest.json`, `build.ps1`; `firmware/` bins get committed). Run `flasher/build.ps1` to compile + stage; serve the dir over localhost or GitHub Pages to flash. The sketch implements Improv Serial, so the page's "Connect to Wi-Fi" button provisions and stores creds in `Preferences`.
- `GLOSSARY.md` — canonical project terms (slot, pipeline, screens, top/bottom button, transfer mode, Improv)
- `docs/adr/` — architecture decision records; add one when making a hard-to-reverse or surprising choice
- `docs/ui-style.md` — visual spec extracted from the sketch's drawing code (palette, geometry, hold-progress indicator). Consult/update it when making UI mockups or changing menu drawing code.
- `mockups/` — HTML interaction studies for UI design; serve over localhost. Mockups must follow `docs/ui-style.md`, not screenshots of other mockups.
- `docs/video-player.md` — architecture, diagrams, timings, ffmpeg recipe
- `docs/transfer.md` — flasher, Improv provisioning, Wi-Fi upload server
- `docs/TODO.md` — planned features (selector UI, sleep, upload tool, etc.)
- `ESP32-S3-Touch-AMOLED-1.75-main/` — Waveshare reference repo (examples, pin_config, media guide). Keep it out of the sketch folder.
- `lady.avi`, `test-video-lady.mp4` — local test media (the .avi goes on the SD card, FAT32)
