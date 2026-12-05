# Scan AVI bytes for JPEG markers instead of parsing the container

Videos must be MJPEG AVI files, but the player never reads the AVI structure. It scans the raw bytes for `FF D8` (JPEG start) and `FF D9` (JPEG end) and treats everything between them as one frame. This keeps the reader trivially small on a microcontroller and works for any MJPEG AVI regardless of header quirks. The cost: a false `FF D8`/`FF D9` pair in non-frame data can produce one corrupt frame (which is then dropped at decode), and the declared frame rate is ignored — playback runs as fast as the pipeline allows.
