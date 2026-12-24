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

The script locates the checkout relative to itself and uses the Arduino IDE's per-user bundled CLI when installed, otherwise `arduino-cli` on `PATH`. Libraries default to `Arduino/libraries` under the Windows Documents folder. Override these with `-CliPath` and `-LibrariesPath`; the `ARDUINO_LIBRARIES_PATH` environment variable also sets the library location. It uses a persistent intermediate cache in ignored `flasher/build/cache` and `--jobs 0` for available CPU cores. Exported binaries go to `flasher/build`.

If script execution is blocked, do not change execution policy automatically. Run the CLI directly from the repo root (set `$cli` to `arduino-cli` if using a standalone installation):

```powershell
$cli = Join-Path $env:LOCALAPPDATA 'Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe'
$libs = if ($env:ARDUINO_LIBRARIES_PATH) { $env:ARDUINO_LIBRARIES_PATH } else { Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Arduino/libraries' }
$prefixMaps = foreach ($entry in @(@((Get-Location).Path, '/src'), @($libs, '/libraries'), @($env:USERPROFILE, '/user'))) {
  if (!$entry[0]) { continue }
  foreach ($prefix in @($entry[0].Replace('\', '/'), $entry[0].Replace('/', '\')) | Select-Object -Unique) {
    '"-ffile-prefix-map=' + $prefix + '=' + $entry[1] + '"'
  }
}
$buildFlags = $prefixMaps -join ' '
& $cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=huge_app --libraries $libs --build-property "compiler.c.extra_flags=$buildFlags" --build-property "compiler.cpp.extra_flags=$buildFlags" --build-path './flasher/build/cache' --output-dir './flasher/build' --jobs 0 .
```

Both build commands use compiler prefix maps to replace checkout, library, and home paths in compiled diagnostics with `/src`, `/libraries`, and `/user`. This keeps personal paths out of published firmware. Arduino IDE builds do not automatically apply these flags; use this workflow for releases and check binaries before publishing.

The boot-logo generator also accepts `ARDUINO_LIBRARIES_PATH`; otherwise its font lookup uses `Documents/Arduino/libraries` under the home folder. Pass the font path as its first argument for a different location.

## Browser photo checks

Run `python tools/test_photos.py` from the repo root. This uses local Chrome in headless mode (without a visible window), a temporary browser profile, and a local test server. Use `--browser "path/to/browser.exe"` for another Chromium-based browser.

The checks cover JPEG conversion and dimensions, crop editing, photo/video renaming with fixed upload extensions, filename validation and cancel behavior, transparent and unsupported photos, batch upload filenames, and AVI generation. Device slideshow timing, shake selection, sleep/resume, and mixed photo/video transitions still need hardware verification.

If using the direct CLI build instead of `build.ps1`, first regenerate the compressed page with `python tools/page_gz.py transfer_page.h transfer_page_gz.h` after editing the upload page.

## Release firmware

Omit `-CompileOnly` to compile and stage binaries in **committed** `flasher/firmware`. Only do this when preparing a firmware update — pushing to `main` publishes them to GitHub Pages. See [Setup](../docs/setup.md) for browser flashing and Wi-Fi setup, and [Transfer implementation](transfer.md) for the manifest and protocol.

## Versioning and releases

Every push to `main` runs `.github/workflows/release.yml`, which computes the next version from conventional commit prefixes (`feat:` → minor, `fix:`/`perf:` → patch, `!:`/`BREAKING CHANGE:` → major, other prefixes → no bump), writes it into `flasher/manifest.json`, tags `v<version>`, and creates a GitHub release. No version bump means no release.
