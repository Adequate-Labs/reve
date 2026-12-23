# Agent guide

Arduino firmware for the Waveshare ESP32-S3-Touch-AMOLED-1.75 (466×466 round display). Plays baseline JPEG photos and silent MJPEG AVI videos from a microSD card.

## Working rules

- Use simple English, explain terms on first use, and keep code minimal. This is an incremental learning project.
- Keep unrelated Arduino source files and the Waveshare reference repo outside the sketch folder.
- Preserve module ownership and cross-core handoffs; read the relevant references below before changing them. Keep input polling responsive even when video setup fails or frames are unavailable.
- For firmware changes, verify with `./flasher/build.ps1 -CompileOnly` (PowerShell). Do not stage release binaries unless intended; see the build guide for setup and a direct CLI fallback.
- Commit logical chunks as you go with conventional prefixes (`feat:`, `fix:`, `docs:`, `chore:`, `refactor:`).
- `README.md` is the user quick start; `docs/` contains only current device operating guides. Keep implementation details in `developer/` and unfinished work in `TODO.md`. Update the user guides when behavior changes.
- Record significant, hard-to-reverse or surprising architectural decisions in `developer/adr/` when agreed, including during planning. Follow existing numbering/format; distinguish Proposed from Accepted. Supersede changed decisions with linked records rather than rewriting history. Before finishing, check whether a record is needed; routine changes need none. A planning decision does not authorize implementation.

## Module map

| Owner | Responsibility |
| --- | --- |
| `memory-ornament.ino` | Display, navigation, settings persistence, wiring modules together |
| `video.cpp` | SD card, mixed-media catalog/previews, decoders, frame slots, core-0 worker |
| `buttons.cpp` | Button hardware, debounce, tap/hold events; screen actions stay in sketch |
| `motion.cpp` | Sensor setup, shake detection, suspend/resume |
| `sleep.cpp` | Activity clock, ordered suspend/resume hooks, sleep and shutdown policy |
| `power.cpp` | Power chip, battery/charging readings, board shutdown |
| `transfer.cpp` | USB Wi-Fi provisioning and upload server, borrowing catalog callbacks |
| `boot.cpp` | Cold-start logo and display fade |

## Read when relevant

| Task | Reference |
| --- | --- |
| Build, dependencies, board setup, tests, release firmware | [Build guide](developer/build.md) |
| Playback, SD catalog/previews, core ownership, transitions | [Media pipeline](developer/video-player.md) |
| Buttons, menu drawing, HTML mockups | [UI style and input](developer/ui-style.md) — update alongside drawing changes; mockups follow this spec |
| Settings persistence, dials, shake policy, sensor module | [Settings and motion](developer/settings.md) |
| Sleep hooks, wake sources, power chip, measurement context | [Sleep and power](developer/power.md) |
| Wi-Fi, USB provisioning, upload HTTP interface, browser conversion/flasher | [Transfer implementation](developer/transfer.md) |
| Board dimensions and mechanical drawings | [Hardware drawings](developer/dimensions/) |
| Architecture rationale | [Decision records](developer/adr/) — preserve history and check status; proposed records are not implemented features |
| User terminology | [Glossary](GLOSSARY.md) |
| Open bugs, verification work, feature ideas | [Backlog](TODO.md) |
| Device operation | [Quick start](README.md), [assembly](docs/assembly.md), [setup](docs/setup.md), [uploads](docs/transfer.md), [controls/settings](docs/controls.md), [power/storage](docs/power.md) |

ADRs retain historical descriptions and paths as recorded. Current upload interface details live in `developer/transfer.md`, including the contract previously documented in `docs/transfer.md`.
