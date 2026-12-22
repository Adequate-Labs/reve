# Build the companion app in a separate repository

Proposed on 2026-12-06; agreed in planning conversation the same day. App not yet started.

The non-technical upload path is a companion mobile app, developed in its own repository rather than inside `memory-ornament`. The app picks a video (the OS photo pickers download cloud items transparently), converts it to MJPEG AVI, joins the ornament's hotspot programmatically ([ADR 0011](0011-softap-transport-for-transfer.md)), and uploads over the same HTTP API the browser page uses. It may also provision home Wi-Fi over BLE so the device joins a LAN and uploads go through station mode.

Reasons for splitting: the app has a different audience (end users vs. OSS/technical users, who keep the flasher-plus-browser path), a different toolchain and release pipeline (app stores), and a different license (MIT or Apache-2.0 for App Store compatibility, independent of the firmware's license).

Consequences: the upload contract in `docs/transfer.md` is the single source of truth both repositories implement against, and the app repo links to it rather than duplicating it. The contract gets a version so the app can detect incompatible firmware. Keeping the app thin (pick, convert, upload) keeps app-store maintenance low; protocol changes live in firmware.
