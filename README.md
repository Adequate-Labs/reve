# Reve Memory Ornament

An open-source holiday ornament that replays your favorite photos and videos.

## Quick start

You need a FAT32 microSD card, a USB cable, Chrome or Edge, and a 2.4 GHz Wi-Fi network.
1. **Assemble.** See [MakerWorld](https://makerworld.com/en/models/3904090-reve-holiday-memory-ornament#profileId-4531356) for instructions
2. **Install firmware.** Power off, insert the microSD card, connect USB, and open the [flasher](https://adequate-labs.github.io/reve/). Choose **Install / Update Firmware** and pick the serial port. Details: [Setup and Wi-Fi](docs/setup.md).
3. **Save Wi-Fi.** After installation, enter your network name and password in the flasher's Wi-Fi prompt. The password goes straight to the device over USB, not over the internet.
4. **Upload memories.** On the ornament, open the menu with the top **PWR** button and select **Wi-Fi Upload**. Open the `http://` address shown on the screen in your browser, pick photos or videos, and press **Upload**. Details: [Adding photos and videos](docs/transfer.md).
5. **Play.** Tap the bottom button to return to playback. The slideshow plays your memories automatically.

Already set up? Start at step 3.

## Guides

- [Assembly](docs/assembly.md)
- [Setup, firmware updates, and Wi-Fi](docs/setup.md)
- [Adding photos and videos](docs/transfer.md)
- [Controls and settings](docs/controls.md)
- [Charging, sleep, and storage](docs/power.md)

## Development

See [AGENTS.md](AGENTS.md) for build instructions and module ownership. Developer references live in `developer/`.

## License

Original project code is available under the [MIT License](LICENSE). Third-party code, fonts, tools, and hardware drawings remain subject to their respective licenses.
