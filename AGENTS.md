# Agent guide

Arduino firmware for the Waveshare ESP32-S3-Touch-AMOLED-1.75 (466×466 round display). Plays MJPEG AVI videos from an SD card; the sketch coordinates separate video, motion, and transfer modules.

## Working rules

- Use simple English, explain terms on first use, and keep code minimal. This is an incremental learning project.
- Keep unrelated Arduino source files and the Waveshare reference repo outside the sketch folder.
- Preserve module ownership and cross-core handoffs; read the relevant docs below before changing them. Keep input polling responsive even when video setup fails or frames are unavailable.
- For firmware changes, verify with `./flasher/build.ps1 -CompileOnly` (PowerShell). Do not stage release binaries unless intended; see the build guide for setup and a direct CLI fallback.
- Commit logical chunks as you go with conventional prefixes (`feat:`, `fix:`, `docs:`, `chore:`, `refactor:`).
- Record significant, hard-to-reverse or surprising architectural decisions in `docs/adr/` when agreed, including during planning. Follow existing numbering/format; distinguish Proposed from Accepted. Supersede changed decisions with linked records rather than rewriting history. Before finishing, check whether a record is needed; routine changes need none. A planning decision does not authorize implementation.

## Read when relevant

| Task | Documentation |
| --- | --- |
| Build, dependencies, board setup, serial debugging | [Build guide](docs/build.md) |
| Playback, SD catalog/previews, core ownership, video conversion | [Video player](docs/video-player.md) |
| Buttons, menu drawing, HTML mockups | [UI style and controls](docs/ui-style.md) — update alongside drawing changes; mockups follow this spec |
| Settings, rotation dials, sensor module, remaining settings work | [Settings status and plan](docs/settings-plan.md) |
| Sleep modes, AXP2101, battery life measurements | [Power](docs/power.md) |
| Wi-Fi, USB provisioning, upload server/API, browser flasher | [Transfer](docs/transfer.md) |
| Architectural changes | [Decision records](docs/adr/) — read relevant decisions and their status |
| Project terminology | [Glossary](GLOSSARY.md) |
| Planned features | [TODO](TODO.md) |
