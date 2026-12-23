# Transfer, provisioning, and browser conversion

User workflows: [Setup](../docs/setup.md) and [Adding content](../docs/transfer.md).

## Ownership and lifecycle

`transfer.cpp` owns Wi-Fi credentials, USB Improv handling, and the port-80 `WebServer`. It receives `TransferCatalog` callbacks (`listJson`, `uploaded`, `removed`) from the sketch; catalog, previews, decoders, and playback stay in `video.cpp`. See [ADR 0010](adr/0010-isolate-networking-behind-catalog-callbacks.md).

Entering TRANSFER first waits for `videoPause()` acknowledgment, then calls `transferInit()` to connect to the saved network. Only that screen calls `transferPoll()` to start/service the server. Leaving calls `transferShutdown()` to stop the server, disconnect Wi-Fi, and clear connection state, then resumes video. The screen continuously refreshes the activity clock to prevent auto sleep.

The firmware joins an existing Wi-Fi network; it does not implement a hotspot. Proposed ADRs are not evidence of implemented behavior.

## USB Wi-Fi setup

`improvPoll()` runs during startup and the main loop. Improv packets contain `IMPROV`, version, type, length, data, and an additive checksum. Implemented commands:

| RPC | Action |
| --- | --- |
| `0x01` | Save credentials, attempt connection, report state and IP URL or error |
| `0x02` | Report current provisioning state and IP URL if connected |
| `0x03` | Report firmware/device information |

Credentials use `Preferences` namespace `wifi`, keys `ssid` and `pass`, not the SD card. They survive restarts and non-erasing firmware updates. Opening USB serial can reset the board, so it announces state every second for the first 15 seconds. Preserve startup polling when changing boot/media initialization. Provisioning connects Wi-Fi but does not start the upload server outside TRANSFER.

## HTTP interface

Base address: the `http://` IP URL displayed on the device. Available while Wi-Fi Upload is open. This is the existing interface for browser and companion clients; there is no version-discovery endpoint.

| Route | Method | Result |
| --- | --- | --- |
| `/` | GET | Gzipped HTML upload page (`text/html`) |
| `/list` | GET | JSON array of photo/video filenames |
| `/upload` | POST | Multipart file streamed to SD root; `200 "ok"` after successful writes, otherwise `500 "upload failed"` |
| `/delete?name=<file>` | GET | Remove sanitized root path; `400` if name missing, `500` on remove failure, `200 "deleted"` on success |

Filenames retain only letters, digits, `.`, `-`, `_`. Extensions `.avi`, `.jpg`, `.jpeg` are preserved case-insensitively; otherwise `.avi` is appended. Clients should send clean names and recognize JPEG as well as AVI entries. Playback discovers both root and `/video`; the HTTP write/delete handlers operate on root paths.

Payloads must be compatible MJPEG AVI or baseline JPEG, with dimensions at most 466×466 and each JPEG under 512 KB. The server does not validate contents. Uploads stream directly to SD; the device never holds a whole video in RAM. Only one uploading client is supported; writes are not queued. There is no authentication or TLS: reachable clients can list, upload, and delete. Treat this as a trusted-LAN-only service.

## Browser conversion

`transfer_page.h` is the readable HTML/JavaScript source. `tools/page_gz.py` generates `transfer_page_gz.h`, served from flash with `Content-Encoding: gzip`. The build script regenerates it when the source is newer; direct CLI builds require manual regeneration after page changes.

The queue accepts photos and videos; processing begins on Upload. Edits include a square crop, video trim, and an upload basename with fixed `.jpg` / `.avi` extension. Save commits edits; Back discards them. Unedited files use a center crop.

Photos decode through the browser, render at 466×466 on a canvas, and encode as baseline JPEG at quality 0.6. Transparent pixels become black; animated image inputs become one still. Browser support determines accepted input formats.

Videos seek in 1/15-second steps through at most 180 seconds, render the selected crop at 466×466, and encode JPEGs at quality 0.6. JavaScript assembles a `Uint8Array` AVI with RIFF/avih, MJPG stream info, movi frames, and idx1. The browser holds the converted video in memory before upload; the device only streams it. A sampled-black-frame check rejects unsupported decoders but can also reject entirely black clips.

## Browser flasher

`flasher/index.html` uses ESP Web Tools over Web Serial, vendored in `flasher/esp-web-tools/` (pinned version, no CDN) so the hosted page serves only repo files. `manifest.json` maps release binaries to flash offsets: bootloader at `0x0`, partitions at `0x8000`, boot_app0 at `0xE000`, sketch at `0x10000`. `flasher/firmware` is committed so it can be served as a static site. GitHub Actions deploys `flasher/` to GitHub Pages (`.github/workflows/pages.yml`) on pushes to `main`. See [Build and release](build.md) before updating those binaries.
