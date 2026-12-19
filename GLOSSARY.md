# Memory Ornament

A round-screen ESP32-S3 device that loops silent videos loaded from a microSD card, with a small button-driven menu and Wi-Fi upload.

## Language

### Video and playback

**Video**:
An AVI file on the SD card whose frames are baseline JPEG images (MJPEG). Always silent, always square or smaller than the 466×466 screen.
_Avoid_: clip, movie, MP4 (MP4s are inputs for conversion, never played)

**Frame**:
A single JPEG image inside a video. Found by scanning bytes for the markers `FF D8` (start) and `FF D9` (end), not by reading the AVI structure.

**Slot**:
One of two shared frame buffers handed between the two CPU cores. A slot cycles through EMPTY → JPEG_READY → PIXEL_READY → EMPTY.
_Avoid_: buffer, frame buffer

**Pipeline**:
The split of work where core 0 reads the SD card and decodes slot 0 while core 1 decodes slot 1 and draws both slots to the screen, in frame order.

**Preview**:
An 80×80 pixel thumbnail made from the first frame of a video, shown in the Videos list. Cached in PSRAM.

### Screens and input

**Screen**:
One of the five device states: PLAYBACK, MENU, VIDEOS, SETTINGS, TRANSFER. Menu screens pause video playback.
_Avoid_: page, view

**Top button**:
The PWR button, physically at the top in the intended orientation. Read over I2C through the TCA9554 expander. Holding it too long powers the device off in hardware, so menu actions fire on release.
_Avoid_: power button, button 1

**Bottom button**:
The BOOT button, physically at the bottom. Read directly on GPIO0, active low.
_Avoid_: boot button, button 2

**Tap**:
Releasing a button before 400 ms. A top tap advances the selection (wrapping); a bottom tap goes back.

**Hold**:
Keeping a button pressed for at least 400 ms. Only the top button has hold actions: hold selects.

### Wi-Fi transfer

**Transfer mode**:
The TRANSFER screen, where the device joins Wi-Fi and serves a web page for uploading videos. The SD card belongs to uploads while in this mode.

**Flasher page**:
The external web page used to flash firmware and provision Wi-Fi. Talks to the device over USB serial using the Improv protocol.
_Avoid_: installer, uploader page

**Improv**:
The serial protocol (`IMPROV` packets) the flasher page uses to hand the device its Wi-Fi credentials. Credentials are stored in flash and reused on boot.
