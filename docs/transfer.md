# Firmware Flashing and Video Upload — How It Works

This document describes two features: the browser flasher in `flasher/` and the Wi-Fi video upload in `transfer.cpp`. The video module in `video.cpp` keeps ownership of the catalog and previews; the sketch connects it to the upload module through three callbacks declared in `transfer.h`.

## The two parts

- The **flasher** is a web page on a computer. It writes firmware to the device over USB. After flashing, it can also send Wi-Fi credentials over the same USB cable.
- **Transfer mode** is a screen on the device. It starts Wi-Fi and runs a web server. A phone or computer opens the page in a browser and sends videos to the SD card.

## The flasher page

The page uses ESP Web Tools.
This is a ready-made web component from ESPHome.
It talks to the chip over WebSerial, the browser's USB serial API.
No software is installed on the computer.
The page needs Chrome or Edge.

The page reads `manifest.json`.
The manifest lists the binary files and where each one goes in flash memory:

| File | Offset | Purpose |
| --- | --- | --- |
| bootloader.bin | 0x0 | First code the chip runs |
| partitions.bin | 0x8000 | Flash layout table |
| boot_app0.bin | 0xE000 | App selection data from the ESP32 core |
| memory-ornament.ino.bin | 0x10000 | The sketch |

`flasher/build.ps1` compiles the sketch and copies these files into `flasher/firmware/`.
For local development, run `./flasher/build.ps1 -CompileOnly` in PowerShell to compile without replacing committed firmware. Both modes reuse intermediate files in ignored `flasher/build/cache`; the exported binaries go to `flasher/build`.
The firmware folder is committed to git so GitHub Pages can serve it.
The page also works from a local server, for example `npx serve flasher`.

## Wi-Fi provisioning over Improv

After flashing, the page shows a "Connect to Wi-Fi" button.
The button speaks a small protocol called Improv Wi-Fi.
Each Improv message is one serial packet: the header `IMPROV`, a version byte, a type byte, a length, the data, and a checksum.

The sketch listens for these packets in the main loop, so provisioning works at any time, not only right after flashing.
Three packet types matter:

```mermaid
sequenceDiagram
    participant P as Flasher page
    participant D as Device
    participant N as NVS flash
    participant W as Wi-Fi router

    P->>D: "Give me your device info" (RPC 0x03)
    D->>P: name, version, chip
    P->>D: "Here are credentials" (RPC 0x01: ssid, password)
    D->>N: Store in Preferences ("wifi" namespace)
    D->>P: State: provisioning
    D->>W: WiFi.begin(ssid, password)
    alt Connected
        D->>P: State: provisioned + URL http://ip
    else Failed
        D->>P: Error: unable to connect
    end
```

Preferences is the ESP32's key-value storage in flash (called NVS).
Credentials survive reboots and re-flashing.
They are never in the code or on the SD card.

## Transfer mode

The menu has a third item: Transfer.
Entering it starts Wi-Fi station mode with the stored credentials.
Station mode means the device joins an existing network like a phone or laptop would.
This matters because the phone keeps its own internet while sending files — for example to fetch videos from Google Photos.

When connected, the device starts two things:

- An mDNS name, `ornament.local`, so the page can be opened by name.
  This only helps clients that resolve mDNS: iOS and macOS do, Android and most Windows browsers do not.
  The IP address on the screen works everywhere.
- A web server on port 80 with four routes.

```mermaid
flowchart TD
    subgraph Device["Device"]
        M["Menu: Transfer"] --> S["Show URL on screen"]
        S --> W["WebServer on port 80"]
    end
    subgraph Browser["Phone or computer browser"]
        PG["Upload page /"] --> CV["Convert each video"]
        CV --> UP["POST /upload"]
    end
    UP -- "multipart file chunks" --> W
    W -- "write chunks as they arrive" --> SD["SD card /name.avi"]
    W -.-> L["GET /list"] & X["GET /delete?name=..."]
```

Entering the Transfer screen waits for the playback worker to pause before starting uploads. Leaving resumes the worker.
Uploads and playback share the same SD bus, so only one runs at a time.
Leaving the screen pauses the server but does not disconnect Wi-Fi.

## What the upload page does

The heavy work happens in the browser, not on the device.
The page is plain HTML and JavaScript. Its readable source is `TRANSFER_PAGE` in `transfer_page.h`; `tools/page_gz.py` generates `transfer_page_gz.h`, which `transfer.cpp` serves from flash with gzip compression. The build script regenerates the compressed page when its source changes.

Selected files collect in a list first; nothing converts until the Upload button is pressed.
The picker accepts photos and videos in the same queue. Each file has an Edit button with a draggable square choosing the 466×466 crop. Videos also have trim controls; photos do not. Files never opened in the editor use a center crop (and the whole clip for videos).

The editor also has an Upload filename field for photos and videos. Only the name is editable; the upload extension is fixed and shown separately (`.jpg` for photos, `.avi` for videos). Save applies the name to the queue and upload; Back discards changes. Names may contain letters, digits, dots, hyphens, and underscores, but cannot be empty or only dots. The original local file and its type are unchanged.

Photos are decoded by the browser, cropped and resized on a canvas, and encoded as a single baseline JPEG at quality 0.6 with a `.jpg` filename. Transparent areas become black. JPEG, PNG, WebP, and other image formats work when the browser can decode them; HEIC/HEIF support depends on the browser. Unsupported photos report an error rather than being sent as videos. Animated image inputs become one still photo.

Photos appear alongside videos in Memories and work with Play, Delete, and Shake to play. Slideshow holds each photo for 15 seconds of visible playback; Manual holds it until selection or shake.

```mermaid
flowchart LR
    subgraph Browser["Browser, per video file"]
        V["video element loads file"] --> K["Seek from trim start to trim end, 1/15 s steps"]
        K --> C["Draw chosen square crop on a 466 x 466 canvas"]
        C --> J["canvas.toBlob: JPEG quality 0.6"]
        J --> A["Wrap all JPEGs in an AVI container in memory"]
        A --> P["POST to /upload"]
    end
    P --> SD["Device writes bytes to SD card"]
```

The AVI is built byte by byte in a `Uint8Array`: the `RIFF` and `avih` headers, the stream info (`MJPG`, 15 fps, 466×466), the `movi` list of JPEG frames, and the `idx1` index.
This works because an MJPEG AVI is simply JPEG images in a wrapper — the same format the ffmpeg recipe in `video-player.md` produces.
No library or ffmpeg is needed.
Conversion is capped at 180 seconds per video.

Uploaded files go to the root of the SD card and appear in the Videos screen right away, preview included.
The page also guards against codecs the browser cannot decode: if every sampled canvas pixel stays black, conversion aborts with an error instead of uploading an all-black AVI.

## Upload API contract (v1)

This is the interface the companion app and any other client implement against.
It is versioned so an app can tell when firmware is too old; changes that break existing clients bump the version.

The server runs on port 80 while the Transfer screen is open.
In station mode the base URL is `http://<device-ip>` (also `http://ornament.local` where mDNS resolves).
A hotspot mode is planned ([ADR 0011](adr/0011-softap-transport-for-transfer.md)); the routes below are identical in both modes.

| Route | Method | Description |
| --- | --- | --- |
| `/` | GET | The browser upload page (`text/html`). Apps can ignore it. |
| `/list` | GET | JSON array of photo/video filenames, e.g. `["lady.avi","photo.jpg"]` |
| `/upload` | POST | Multipart file upload. Streams bytes to the sanitized filename on SD. Returns `200 "ok"` on successful writes, `500` on open/write failure. |
| `/delete?name=<file>` | GET | Deletes `/name` from the SD card. `400` if `name` is missing. |

Rules a client must follow:

- Filenames are sanitized on the device: only letters, digits, `.`, `-`, `_` survive; anything else is dropped. `.avi`, `.jpg`, and `.jpeg` extensions are preserved (case-insensitive); otherwise `.avi` is appended for compatibility. Send clean names and expect the sanitized result in `/list`.
- Payloads must be marker-scannable MJPEG AVI or baseline JPEG photos at most 466×466 pixels and under 512 KB per JPEG (see `video-player.md`). The server does not validate image contents — an invalid file may store successfully but fail to display.
- This is an additive extension to v1: the route shapes and AVI behavior are unchanged, but `/list` may now include JPEG filenames. Clients should filter supported extensions.
- One client at a time; writes are not queued. Uploads only proceed while the Transfer screen is open.
- No authentication. Anyone who can reach the server can list, upload, and delete.

Planned contract additions (not implemented): a `GET /version` route returning the contract version, and the hotspot transport itself.

## Memory and flash use

The web features roughly doubled the sketch size (about 87% of flash).
The upload path streams each chunk straight to SD — no video file is ever held in RAM on the device.

## Limits that are known

- There is no password on the upload page. Anyone on the same Wi-Fi can add or delete files.
- Uploads stall if the user leaves the Transfer screen.
- Only one client should upload at a time; writes are not queued.
- The browser page needs seek support for the video format. MP4 (H.264) works in all major browsers; some formats (HEVC, MKV) depend on the browser.
