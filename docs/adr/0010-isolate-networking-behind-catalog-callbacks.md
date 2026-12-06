# Isolate networking behind catalog callbacks

Accepted; recorded retrospectively on 2026-12-06 from commit `c5774d6`, `AGENTS.md`, `docs/transfer.md`, and `docs/video-player.md`.

Keep Wi-Fi, Improv Serial, HTTP handling, and the embedded upload page in the transfer module rather than in the sketch. Commit `c5774d6` records the intent to isolate networking from sketch rebuilds while keeping transfer state and the upload page private. `transfer_page.h` is included only by `transfer.cpp`, so editing the page does not recompile the sketch.

The transfer module receives three catalog callbacks for listing videos, registering an upload, and removing a video. It reports status changes rather than drawing the device's menu UI. Compared with keeping networking inline or letting it directly own playback data, this adds a small callback interface but keeps networking changes separate from video state and screen drawing.

At extraction, the sketch owned the catalog and previews. Their current owner is `video.cpp`, which also owns the playback pipeline; the sketch connects its callbacks to transfer and retains screen navigation and menu drawing. This later ownership change does not move catalog ownership into networking. The module boundary preserves the existing SD pause behavior; it does not introduce an acknowledged SD handoff (see [ADR 0008](0008-pause-playback-during-transfer.md)).
