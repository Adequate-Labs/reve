# Pause playback during Transfer mode instead of sharing SD access

Accepted; recorded retrospectively on 2026-12-06 from `docs/transfer.md` and `docs/video-player.md`.

Playback and HTTP uploads use the same SD card and bus. While the Transfer screen is open, the video worker pauses instead of continuing playback reads alongside file operations. This chooses separate playback and transfer modes over concurrent SD access, avoiding the need to coordinate ongoing playback reads with uploads and deletions.

The consequence is that video playback is unavailable during Transfer mode, and leaving that screen pauses HTTP service, so uploads can stall. The existing worker pause check is not an acknowledged handoff: it does not prove an in-progress SD read has finished before transfer operations begin. This record documents the mode separation, not a guarantee of race-free SD access.
