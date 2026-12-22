# Memory Ornament

A round-screen photo and video player built on the Waveshare ESP32-S3-Touch-AMOLED-1.75. It plays silent memories from a microSD card, with button controls, shake-to-play, and browser-based Wi-Fi uploads.

## Quick start

You need a FAT32 microSD card, a USB data cable, and a computer running Chrome or Edge for initial setup. Wi-Fi uploads require a 2.4 GHz network shared with your phone or computer.

1. **Set up the device.** With power off, insert the microSD card and connect USB. If firmware is not installed, open the [flasher page](flasher/index.html) through an HTTPS or localhost web server, choose **Install / Update Firmware**, and select the device's serial port. Follow [Setup and Wi-Fi](docs/setup.md) for the full process.
2. **Save your Wi-Fi network.** After installation, use the flasher's Wi-Fi setup prompt to send your network name and password over USB.
3. **Open Wi-Fi Upload.** Tap the top **PWR** button to open the menu. Tap it to move down to **Wi-Fi Upload**, then hold briefly to select. On your phone or computer, open the `http://` IP address shown on the ornament.
4. **Add memories.** Pick photos or videos, optionally crop or trim with **Edit**, then press **Upload**. Keep the device on Wi-Fi Upload until the batch finishes. See [Adding photos and videos](docs/transfer.md).
5. **Play.** Tap the bottom **BOOT** button to leave Wi-Fi Upload, then again to return to playback. Slideshow advances through your memories automatically; photos stay visible for 15 seconds.

Already set up? Start at step 3 to add more memories. Playback itself does not need Wi-Fi or USB.

## Everyday controls

- **Top tap:** open the menu during playback; move to the next item in menus.
- **Top hold (about 0.4 seconds):** select or save. Release after the action; a much longer hold can power the board off.
- **Bottom tap:** go back or cancel.
- **Wake from sleep:** tap bottom, or briefly press and hold top. Shaking does not wake the device.

Use **Memories** to play or delete an individual item. Use **Settings** for brightness, playback mode, auto sleep, and shake behavior. The screen is not touch-operated.

## Guides

- [Setup, firmware updates, and Wi-Fi](docs/setup.md)
- [Adding photos and videos, supported formats, and upload troubleshooting](docs/transfer.md)
- [Controls, choosing memories, and settings](docs/controls.md)
- [Charging, sleep, battery life, and storage](docs/power.md)

## Development

For build instructions, module ownership, UI specifications, and decision records, start with [AGENTS.md](AGENTS.md). Developer references live in `developer/`; `docs/` is the device user guide.
