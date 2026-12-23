# Setup and Wi-Fi

## Before you start

- Device: Waveshare ESP32-S3-Touch-AMOLED-1.75, with a 466×466 round display.
- A microSD card formatted as **FAT32**. Formatting erases a card, so back up any files first. Insert or remove it only with the device powered off.
- A USB **data** cable and a computer running Chrome or Edge. A charging-only cable cannot install firmware or set up Wi-Fi.
- A **2.4 GHz Wi-Fi network**. Your phone or computer must join the same network to upload content.

If the device already plays memories and has the right Wi-Fi saved, go straight to [adding content](transfer.md).

## Install or update firmware

Flashing writes the device software over USB; it is separate from adding photos and videos.

1. Connect the ornament to the computer over USB.
2. Open the [flasher page](https://adequate-labs.github.io/reve/) in Chrome or Edge. It is hosted on GitHub Pages and requires no local setup. (When developing changes to the flasher itself, serve the `flasher/` folder over localhost instead — for example `npx serve flasher` — since opening the HTML file directly from disk does not work.)
3. Click **Install / Update Firmware**, allow serial access, and select the ornament's serial port.
4. Follow the installation prompts. Keep USB connected until installation completes and the device restarts.
5. When offered Wi-Fi setup, enter your network name and password.

The flasher installs the firmware packaged with the page, not unbuilt source changes. Updating firmware does not replace content on the microSD card. Saved settings and Wi-Fi normally remain unless you choose an erase option.

## Set up or change Wi-Fi

Use the flasher's connection dialog over USB to configure Wi-Fi, including on an already-flashed device; reinstalling firmware is not required. Close any serial monitor first so the browser can open the port.

The ornament remembers the network across power cycles. To use another router or change the password, repeat Wi-Fi setup over USB.

To upload, open **Menu → Wi-Fi Upload** on the ornament. Once connected, the screen shows its current `http://` IP address. Open that exact address on a phone or computer on the same network. Check the screen each time: the router may assign a different address later. The upload page is available only while Wi-Fi Upload is open; a successful Wi-Fi setup alone does not start it.

## If setup fails

| Problem | What to check |
| --- | --- |
| No serial port appears | Use Chrome or Edge on a computer, try another data cable or USB port, and close other apps using the port. |
| Browser blocks serial access | Use HTTPS or localhost and allow the browser's serial permission prompt. |
| “No Wi-Fi saved” | Configure Wi-Fi over USB using the flasher page. |
| “Connecting...” or “Connect failed” | Check 2.4 GHz coverage, network name, and password. Save credentials again if necessary, then leave and reopen Wi-Fi Upload. |
| Connected, but upload page will not open | Keep Wi-Fi Upload open, use the displayed `http://` address, and put both devices on the same network. Guest networks or client isolation may block device-to-device traffic. |

Next: [add your first photos and videos](transfer.md).
