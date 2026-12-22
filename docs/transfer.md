# Adding photos and videos

The browser upload page converts your files to the ornament's format before sending them over Wi-Fi. No conversion app is needed. If Wi-Fi is not configured yet, start with [Setup](setup.md).

## Upload from a phone or computer

1. Join the same Wi-Fi network as the ornament.
2. On the ornament, open **Menu → Wi-Fi Upload**. Wait for its IP address to appear.
3. Open the displayed `http://` address in your browser.
4. Select photos, videos, or a mixture of both. Selecting files only adds them to the queue; it does not start an upload.
5. Optionally press **Edit** on each file to adjust its crop, video trim, or upload filename.
6. Press **Upload**. Keep the browser open and the ornament on Wi-Fi Upload until the batch finishes. Conversion can take time for longer videos.
7. Tap bottom on the ornament to leave Wi-Fi Upload, then again to return to playback. New files appear in **Memories** without a restart.

Playback pauses and auto sleep is disabled while Wi-Fi Upload is open. Leaving that screen stops the server and disconnects Wi-Fi, so wait for uploads to finish first. Only use one uploading browser at a time.

**Use a trusted network.** The upload server uses unencrypted HTTP and has no login. Anyone who can reach it can list, upload, or delete files while Wi-Fi Upload is open. Do not expose it to the internet.

## Crop, trim, and name files

- Drag the square crop in **Edit** to choose the area shown on the 466×466 display. The round screen hides the corners, so keep important subjects near the center.
- For videos, adjust the trim controls to select a segment of up to **180 seconds**. Videos are converted without sound.
- Without edits, files use a center crop; videos start at the beginning and are limited to 180 seconds.
- **Upload filename** changes the name sent to the ornament, not your original file. Use letters, digits, dots, hyphens, or underscores; the name cannot be empty or only dots. The extension is fixed: `.jpg` for photos, `.avi` for videos.
- **Save** applies edits. **Back** discards unsaved changes.

Keep the original files backed up. To replace an existing memory, delete the old copy first and upload again, or use a new filename.

## Supported inputs

Photos work if the browser can decode them, including common JPEG, PNG, and WebP files. HEIC/HEIF support depends on the browser. Animated images become a single still photo, and transparent areas become black.

For videos, H.264 MP4 is the most reliable input. Other formats, including HEVC and MKV, depend on browser support. The browser produces a square MJPEG AVI: a video made of JPEG frames. It samples at 15 frames per second, but the ornament plays at its available decoding speed, not necessarily the source speed.

## Copy directly to the SD card

Wi-Fi is optional if you prepare compatible files yourself. Power the ornament off before removing the card, then use a card reader to copy files to the card's root or `/video` folder. The card must use FAT32. Safely eject it before reinserting it in the powered-off ornament.

Compatible files:

- **Photos:** baseline JPEG (`.jpg` or `.jpeg`), no larger than 466×466 pixels and under 512 KB.
- **Videos:** MJPEG in an AVI container (`.avi`), with baseline JPEG frames no larger than 466×466 pixels and under 512 KB each. MP4 files cannot play directly.

For example, with FFmpeg installed on your computer:

```powershell
ffmpeg -hide_banner -y -i "input.mp4" -map 0:v:0 -map_metadata -1 -vf "fps=10,crop='min(iw\,ih)':'min(iw\,ih)',scale=466:466,setsar=1" -c:v mjpeg -q:v 6 -pix_fmt yuvj420p -tag:v MJPG -an -f avi "video.avi"
```

This center-crops the input to a square, resizes it, and removes audio. The browser upload workflow is simpler if you want to choose the crop or trim visually.

## Troubleshooting

| Problem | What to try |
| --- | --- |
| Upload page does not open | Use the current address on the ornament, including `http://`, keep Wi-Fi Upload open, and check both devices are on the same network. See [Wi-Fi troubleshooting](setup.md#if-setup-fails). |
| “Failed to fetch” or interrupted upload | Check the network and keep Wi-Fi Upload open. Reopen the displayed address and check which files arrived before retrying. Delete an incomplete copy before uploading it again. |
| Unsupported photo or video | Convert the photo to JPEG or the video to H.264 MP4 on your computer, then retry. Renaming an extension does not convert a file. |
| Video reports that it decoded to black | The browser may not support its codec. Try H.264 MP4. Entirely black clips can also trigger this check. |
| “No memories found” or blank playback | Check the card is FAT32, files are in the root or `/video`, and files meet the format limits above. A successful file transfer alone does not guarantee that a manually prepared file can play. |
| Black screen after uploading | Try opening **Memories** and selecting **Play**. If the device is unresponsive, restart it and check the uploaded files. Keep originals so you can replace incomplete files. |

To play or delete individual files on the ornament, see [Controls](controls.md).
