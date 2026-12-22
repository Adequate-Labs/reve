# Media catalog and playback pipeline

`video.cpp` / `video.h` own media playback. For supported files and direct SD preparation, see the [user guide](../docs/transfer.md#copy-directly-to-the-sd-card).

## Ownership

- The sketch owns the display, navigation, and input polling. `videoPoll(active)` draws at most one frame on core 1, only during PLAYBACK. Keep button and motion polling responsive when initialization fails or frames are unavailable.
- The video module owns SD discovery, catalog entries and preview pixels, the open file, JPEG decoders, buffers, and the core-0 worker. Previews reuse its reader and decoder, so they remain in this module.
- `videoSetup()` borrows an initialized display, a startup polling callback for Improv, and a transfer-state callback. The worker calls the state callback on core 0: it must only read state, never draw or mutate it.
- The UI borrows entries through `videoEntries()` and requests changes through `videoSelect()`. Never free preview pixels or retain entry references across uploads or deletion.
- Entering TRANSFER waits for `videoPause()` before allowing upload callbacks to reuse SD and the preview decoder. Leaving calls `videoResume()`. Uploads refresh previews and request reopening the selection.

## Catalog and transitions

Startup scans `/` and `/video` for `.avi`, `.jpg`, and `.jpeg` (case-insensitive). Photos and videos share the catalog, Memories actions, and shake selection. Each preview is an 80×80 center crop in PSRAM (12,800 bytes). Buffers and the worker initialize even with an empty catalog, allowing the first upload to play without rebooting.

`videoSelect()` requests a worker-side switch that resets slots and the read buffer before acknowledgment. In Slideshow, end-of-file sets `advanceQueued` and stops reading. Core 1 drains queued frames before requesting the next selection. Do not reset slots in the worker on EOF: core 1 may be mid-draw, producing stale pixels in the transition.

A photo is decoded once through the slot pipeline and retained in `lastBuf`. Slideshow counts 15 seconds of visible playback after the fade; menus, transfer, and sleep do not consume that time. Manual holds the photo, and a single-photo catalog does not transition to itself.

Switches crossfade from the last drawn frame to the new first frame in 12 steps. While fading, the worker fills only slot 0 and pre-blends into double-buffered `blendBuf` on core 0; core 1 draws the previous step. `lastBuf` retains the displayed frame by pointer swap.

## Cross-core handoff

The slot states are `EMPTY → JPEG_READY → PIXEL_READY → EMPTY`:

| Work | Owner |
| --- | --- |
| Read SD and fill either empty JPEG slot | Core 0 |
| Decode slot 0 | Core 0 |
| Decode slot 1 | Core 1 |
| Draw either slot in order, then free it | Core 1 |

Handoff uses `volatile` flags rather than mutexes. Preserve that ownership protocol unless deliberately replacing it with synchronization; see [ADR 0002](adr/0002-dual-core-slot-pipeline.md). JPEGDEC uses `RGB565_LITTLE_ENDIAN`; the display receives whole frames through `draw16bitRGBBitmap()`.

The reader scans for JPEG markers `FF D8` / `FF D9`, not AVI structure. It skips decode failures and plays at available decoding speed rather than container timestamps. Oversized frames are truncated at 512 KB; accidental marker matches can corrupt a frame. See [ADR 0001](adr/0001-scan-avi-for-jpeg-markers.md).

## Pause and stop

`videoPause()` lets the worker finish its operation, acknowledge, and block on a FreeRTOS task notification. It waits up to 500 ms; callers must cancel sleep/transfer if acknowledgment fails. `videoResume()` preserves the open file, slots, and selection. `videoStop()` releases a paused worker so it can close the file and call `SD_MMC.end()`, waiting up to 500 ms for `stopped` (or unmounting directly if no worker started).

## Memory

Large buffers use PSRAM, the board's external RAM. Enable **OPI PSRAM** when building.

| Buffer | Allocation |
| --- | --- |
| `jpegBuf` ×2 | 512 KB each |
| `pixBuf` ×2 | 466×466 RGB565 pixels each (about 435 KB) |
| `lastBuf` | One frame |
| `blendBuf` ×2 | One frame each |
| `rdbuf` | 16 KB |

## Boot display

On `ESP_RST_POWERON` only, `boot.cpp` animates the “rêve” logo and holds it during SD mount and preview generation. Startup continues polling Improv. `bootFadeOut()` dips the wordmark to black, and `videoPrimeFade(nullptr, 0, 0)` queues the initial playback fade. Flash/crash/deep-sleep resets skip the logo. `tools/make_boot_logo.py` generates `boot_logo_glyph.h`.
