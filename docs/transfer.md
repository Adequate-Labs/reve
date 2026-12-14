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

While the Transfer screen is open, the video worker stops reading the SD card.
Uploads and playback share the same SD bus, so only one runs at a time.
Leaving the screen pauses the server but does not disconnect Wi-Fi.

## What the upload page does

The heavy work happens in the browser, not on the device.
The page is plain HTML and JavaScript served from flash (`TRANSFER_PAGE` in `transfer_page.h`, included only by `transfer.cpp`).

Selected files collect in a list first; nothing converts until the Upload button is pressed.
Each file has an Edit button that opens a small editor: two sliders pick the start and end of the clip (trim), and a draggable square picks which part of the frame becomes the 466×466 crop. The square is fixed size — only its position moves. Files never opened in the editor keep the defaults: the whole clip and a center crop.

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
| `/list` | GET | JSON array of video filenames, e.g. `["lady.avi","clip.avi"]` |
| `/upload` | POST | Multipart file upload. Writes bytes to `/name.avi` on the SD card as they arrive. Returns `200 "ok"`. |
| `/delete?name=<file>` | GET | Deletes `/name` from the SD card. `400` if `name` is missing. |

Rules a client must follow:

- Filenames are sanitized on the device: only letters, digits, `.`, `-`, `_` survive; anything else is dropped. `.avi` is appended if missing. Send clean names and expect the sanitized result back in `/list`.
- The payload must be the marker-scannable MJPEG AVI the player expects (see `video-player.md`). The server does not validate the format — a bad file stores fine and fails at playback.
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
