# Top-button-only navigation; bottom is tap-to-back

Superseded by [0016](0016-two-button-navigation.md) — taps navigate
up/down again and back moved to a bottom hold.

Accepted on 2026-12-06; extends the dial pattern from
[0014](0014-cycle-dials-with-top-button.md) to all screens.

Two-direction navigation (top tap up, bottom tap down, hold bottom back)
split navigation across both buttons and made every menu traversal a
two-thumb exercise. Now the top button owns all forward movement: a tap
advances the selection down one row (wrapping to the top) in menus,
settings, the video carousel, and option submenus — the same cycle-forward
gesture the dials adopted in 0014. Hold top selects/enters as before.

The bottom button is now purely "back": a tap (no hold) leaves the current
screen or cancels an open editor, restoring brightness previews just as
hold-bottom did before. Its bezel indicator drops the hold-progress arc
and keeps only the back arrow glyph. Leaving the Transfer screen now calls
`transferShutdown()` so Wi-Fi actually turns off (with `wifiStarted` reset
so re-entry can reconnect).
