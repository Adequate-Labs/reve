# Video Player — How It Works

This document describes the video module in `video.cpp` / `video.h`. The sketch in `memory-ornament.ino` owns the display and screen navigation, and calls the module to initialize playback and draw frames.

## Module ownership

- `video.cpp` owns SD discovery, the video catalog, preview pixels, the open playback file, JPEG decoders, both slots, and the worker task. These stay together because preview generation reuses the playback reader and decoder.
- `videoSetup` borrows an already initialized display, a startup polling function (Improv), and a transfer-state function. The worker calls the transfer-state function on core 0; it must only read the current state, not draw or change it. Transfer retains its existing pause check.
- Auto-sleep uses `videoPause()` separately: the worker finishes its current operation, acknowledges the request, and blocks on a FreeRTOS task notification. The caller waits up to 500 ms and cancels sleep if it times out. `videoResume()` releases the worker without resetting the file, slots, or current video. `videoStop()` also releases a paused worker so it can close the SD card before full power-off.
- The UI borrows the catalog through `videoEntries()` and requests switches through `videoSelect()`. It must not free preview pixels or retain catalog-entry references across upload/deletion.
- `videoPoll(active)` draws at most one frame on core 1, only when the Playback screen is active. Button and motion polling remain in the sketch and continue even if video initialization fails.
- `videoStop()` asks the worker to close the file and `SD_MMC.end()` before deep sleep; it waits up to 500 ms for the worker's `stopped` flag (or unmounts directly if the worker never started).
- Transfer uses the module's existing list/upload/remove callbacks. Entering Transfer waits for `videoPause()` to acknowledge that SD access has stopped; leaving calls `videoResume()`. Preview generation may then safely reuse the reader and slot 0 decoder. An upload refreshes its preview and requests reopening the current selection before playback resumes.

## Catalog and playback details

- Startup scans `/` and `/video` for `.avi`, `.jpg`, and `.jpeg` files (case-insensitive). Photos and videos share the Memories screen, previews, deletion, and shake-to-play selection. Previews are 80×80 center crops cached in PSRAM, 12,800 bytes each.
- Photos must be baseline JPEG, at most 466×466 pixels and under 512 KB. The browser converts supported image formats to this size and format, using the same square crop editor without video trim controls. Unsupported formats report an error; HEIC support depends on the browser.
- A photo is decoded once through the existing slot pipeline and retained in `lastBuf`. Slideshow advances after 15 seconds of visible playback after the fade finishes. Menus, transfer, and sleep do not consume that time. Manual mode holds the photo until a selection or shake. A single-item catalog holds the photo instead of transitioning to itself.
- Buffers and the worker are initialized even with an empty catalog, so the first upload can play without rebooting.
- `videoCurrent()` gives the current selection. A switch requested through
  `videoSelect()` is performed by the worker, which resets both frame slots
  and the SD read buffer before acknowledging it.
- Every switch (manual select and slideshow end-of-file advance) crossfades:
  the worker fills only slot 0 while `fading`, then pre-blends each step
  into a double-buffered `blendBuf` on core 0 while `videoPoll` draws the
  previous step — 12 steps from the last drawn frame (kept in `lastBuf`
  via pointer swap) to the new video's first decoded frame.
- Slot handoff uses `volatile` flags, not mutexes. Preserve the ownership
  protocol unless deliberately introducing real synchronization; see
  [ADR 0002](adr/0002-dual-core-slot-pipeline.md).
- JPEGDEC uses `RGB565_LITTLE_ENDIAN`; check this flag if colors look swapped.
  `gfx->draw16bitRGBBitmap` pushes each complete frame.

## What the software does

The device plays a video file in a loop.
The file is on a microSD card.
The file is an AVI file.
Each frame of the video is a JPEG image.
The screen is a 466 by 466 pixel AMOLED display.
The video has no sound.

## The main idea

The chip is an ESP32-S3.
It has two CPU cores.
The two cores do work at the same time.
This is called a pipeline.

Two data areas are used.
They are called slots.
Frames go to the slots one after the other.
Frame 0 goes to slot 0, frame 1 goes to slot 1, frame 2 goes to slot 0 again.

Slot ownership:

- Core 0 reads the SD card and fills both slots with JPEG data.
- Core 0 decodes slot 0 only.
- Core 1 decodes slot 1 only.
- Core 1 draws both slots on the screen, always in frame order.

## Flow diagram

```mermaid
flowchart TD
    subgraph Setup["Startup (runs one time)"]
        A1["Start the display"] --> A2["Mount the SD card"]
        A2 --> A3["Find the first .avi file"]
        A3 --> A4["Reserve memory in PSRAM"]
        A4 --> A5["Start the worker on core 0"]
    end

    subgraph Cores["The two cores"]
        direction LR
        subgraph Core0["Core 0 — worker task"]
            B1["Read bytes from SD card"] --> B2["Find JPEG start and end markers"]
            B2 --> B3["Copy the frame into a free slot"]
            B3 --> B4["Decode slot 0 frames"]
        end
        subgraph Core1["Core 1 — main loop"]
            C1["Wait for the next slot"] --> C2["Decode slot 1 frames"]
            C2 --> C3["Draw the finished frame on the screen"]
            C3 --> C4["Free the slot"]
        end
    end

    Setup --> Cores
```

## Data flow for one frame

Each slot has a state: EMPTY, JPEG_READY, PIXEL_READY.
The state tells each core what it is permitted to do.
Core 0 fills an EMPTY slot with JPEG data.
The owner core decodes a JPEG_READY slot into pixels.
Core 1 draws a PIXEL_READY slot, then makes it EMPTY again.
This keeps the two cores from changing the same data at the same time.

```mermaid
sequenceDiagram
    participant SD as SD card
    participant JB as JPEG buffer (PSRAM)
    participant C0 as Core 0
    participant C1 as Core 1
    participant PB as Pixel buffer (PSRAM)
    participant SC as Screen

    C0->>SD: Read bytes in 16 KB pieces
    C0->>JB: Copy bytes between markers FF D8 and FF D9
    C0->>C0: Decode JPEG to RGB565 pixels (slot 0)
    C1->>C1: Decode JPEG to RGB565 pixels (slot 1)
    C0->>PB: Write decoded pixels
    C1->>PB: Write decoded pixels
    C1->>SC: Send the full frame in one write
```

## How a frame is found in the file

The code does not read the AVI structure.
It scans the bytes of the file.
A JPEG image starts with the bytes FF D8.
A JPEG image ends with the bytes FF D9.
The code copies the bytes between these markers into a buffer.
At the end of the file the code goes back to the start.
This makes the video play in a loop.

## Memory use

The large data areas are in PSRAM.
PSRAM is the slow external memory of the board.
It is large: 8 MB.
It must be enabled in the Arduino IDE.
The setting is Tools, then PSRAM, then OPI PSRAM.

| Data area | Size | Purpose |
| --- | --- | --- |
| jpegBuf, two times | 512 KB each | Holds one encoded JPEG frame |
| pixBuf, two times | about 435 KB each | Holds one decoded frame |
| lastBuf | about 435 KB | Last drawn frame (crossfade source) |
| blendBuf, two times | about 435 KB each | Double-buffered crossfade output |
| rdbuf | 16 KB | Holds one piece of SD card data |

## Speed limits

Measured times for one 466 by 466 frame:

| Step | Time |
| --- | --- |
| Read from SD card | 57 ms. Hidden by the pipeline |
| Decode the JPEG | about 145 ms per core |
| Draw on the screen | about 40 ms |

The JPEG decode is the slowest step.
The two cores decode two frames at the same time.
This almost doubles the frame rate.

## How to make the video file

MP4 files are not supported.
Use FFmpeg on a computer to convert them:

```powershell
ffmpeg -hide_banner -y -i "input.mp4" -map 0:v:0 -map_metadata -1 -vf "fps=10,crop='min(iw\,ih)':'min(iw\,ih)',scale=466:466,setsar=1" -c:v mjpeg -q:v 6 -pix_fmt yuvj420p -tag:v MJPG -an -f avi "video.avi"
```

Rules for the video file:

- AVI container, MJPEG video stream, baseline JPEG frames.
- Maximum size is 466 by 466 pixels.
- No audio.
- Copy the file to the root of the SD card, or to the folder /video.
- The SD card must use the FAT32 format.

## Limits that are known

- Bytes in the file that look like FF D8 or FF D9 by accident can cause one bad frame. The next frame will be good again.
- The video plays as fast as it can. It does not follow the frame rate in the file.
- A frame that is larger than 512 KB is cut off. The image will be bad for that frame.
- If the decode of a frame fails, the frame is skipped.
