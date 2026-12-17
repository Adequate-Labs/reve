# Build and board setup

## Dependencies and Arduino IDE

- Board: **ESP32S3 Dev Module**, for the Waveshare ESP32-S3-Touch-AMOLED-1.75 (QSPI CO5300 display).
- Copy `examples/arduino/libraries/*` from Waveshare's reference bundle into the Arduino libraries folder. The reference repo is a sibling workspace, not part of this sketch.
- Board pins are in `Mylibrary/pin_config.h`. `lv_conf.h` must sit next to `lvgl/`; preserve `LV_MEM_CUSTOM 1` and `LV_USE_SJPG 1`. Drawing currently uses Arduino_GFX, not LVGL.
- Install **JPEGDEC** by Larry Bank through Library Manager. SensorLib comes from the bundled libraries.
- Set **Tools → PSRAM → OPI PSRAM**. Without it, frame-buffer allocation fails; check Serial for diagnostics.
- Serial monitor: **115200 baud**, for startup failures and per-frame timings.

## Development verification

From the repo root in PowerShell:

```powershell
./flasher/build.ps1 -CompileOnly
```

The script uses the local CLI/library paths below, a persistent intermediate cache in ignored `flasher/build/cache`, and `--jobs 0` for available CPU cores. Exported binaries go to `flasher/build`.

If script execution is blocked, do not change execution policy automatically. Run the CLI directly:

```powershell
& 'arduino-cli' compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=huge_app --libraries 'Arduino/libraries' --build-path './flasher/build/cache' --output-dir './flasher/build' --jobs 0 '.'
```

Arduino IDE and CLI builds can use different caches; compare build timings within the same workflow. Source-file splitting does not change firmware upload speed.

## Browser photo checks

Run `python tools/test_photos.py` from the repo root. This uses local Chrome in headless mode (without a visible window), a temporary browser profile, and a local test server. Use `--browser "path/to/browser.exe"` for another Chromium-based browser.

The checks cover JPEG conversion and dimensions, crop editing, photo/video renaming with fixed upload extensions, filename validation and cancel behavior, transparent and unsupported photos, batch upload filenames, and AVI generation. Device slideshow timing, shake selection, sleep/resume, and mixed photo/video transitions still need hardware verification.

If using the direct CLI build instead of `build.ps1`, first regenerate the compressed page with `python tools/page_gz.py transfer_page.h transfer_page_gz.h` after editing the upload page.

## Release firmware

Omit `-CompileOnly` to compile and stage binaries in **committed** `flasher/firmware`. Only do this when preparing a firmware update. See [Transfer](transfer.md) for browser flashing and provisioning.
