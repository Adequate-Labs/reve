# Controls and settings

The two buttons are on the right edge: **PWR** at the top and **BOOT** at the bottom. This firmware uses buttons, not touch input.

![Button controls: PWR tap navigates, short hold selects, long hold powers on or off; BOOT tap goes back](controls.png)

## Navigation

| Action | Result |
| --- | --- |
| Tap top during playback | Open the menu. |
| Tap top in a menu | Move down one item, wrapping back to the first. |
| Hold top for about 0.4 seconds | Select the highlighted item, open an editor, or save a value. |
| Tap bottom | Go back one screen or cancel an edit. From the main menu, return to playback. |

Release top after a hold action. Continuing to hold it can trigger the board's hardware power-off. Bottom holds have no menu action.

The menu contains **Memories**, **Settings**, and **Wi-Fi Upload**. Playback pauses while menus are open. A battery indicator appears at the bottom of menu screens.

## Choose or delete a memory

1. Open **Memories**.
2. Tap top to browse the photo/video previews.
3. Hold top on an item to open its **Play / Delete** actions.
4. Tap top to choose an action, then hold top to perform it.

**Play** returns to playback without changing the playback mode. **Delete** removes the file from the SD card immediately; there is no separate confirmation or undo. Keep originals elsewhere.

## Settings

Open **Settings**, tap top to choose a row, and hold top to edit. Tap top to cycle values, then hold top to save. Tap bottom to cancel. Brightness and sensitivity wrap from 10 back to 1. Saved values remain after a restart.

| Setting | Options and behavior |
| --- | --- |
| **Brightness** | 1–10. Changes preview immediately; cancel restores the saved level. Lower brightness saves power. |
| **Playback** | **Slideshow** (default) advances sequentially through the catalog and wraps. Each video plays once; each photo stays visible for 15 seconds after its fade. **Manual** loops the selected video or holds the selected photo until you choose another item or shake. |
| **Auto sleep** | 30 sec, 1 min, **2 min** (default), 5 min, 15 min, 30 min, 1 hour, 1 day, or Never. Button activity and detected shakes reset the idle timer. |
| **Shake to play** | **Random** (default) chooses a different memory; **Next** advances to the next item; **Off** disables shake selection. Applies only during playback. |
| **Shake Sensitivity** | 1–10, default 5. Higher values respond to gentler shakes. |

Photo display time excludes time in menus, Wi-Fi Upload, and sleep. With a single memory, a video loops and a photo stays visible. Videos are silent; playback speed depends on decoding speed rather than the source video's timing.

Shake selection has a short cooldown to avoid repeatedly switching during one movement. It is disabled during the first three seconds after startup and outside playback.

## Sleep and wake

Auto sleep turns the screen off and pauses playback. Tap bottom to wake, or briefly press and hold top; a very quick top tap can be missed. The wake press does not also navigate a menu. Shaking does not wake the device.

After three days continuously asleep, the device enters deep sleep and the next start is a fresh boot. See [Power and storage](power.md) for charging, runtime estimates, and long-term care.
