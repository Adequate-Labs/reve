# One-button navigation: top owns movement, bottom tap is back

Accepted on 2026-12-19; supersedes
[0016](0016-two-button-navigation.md) and restores the model of
[0015](0015-top-only-navigation.md).

Two-button navigation (top up, bottom down, hold bottom back) was
restored in 0016 because reaching a row just above the cursor meant
cycling the whole list. In practice that annoyance only bites on long
lists like the video carousel, while splitting every traversal across
two buttons — and holding bottom just to leave a screen — is annoying
on every screen, every time.

The top button again owns all forward movement: a tap advances the
selection down one row, **wrapping** to the top, in menus, settings,
option submenus, the video carousel, and the Play/Delete submenu.
Dials cycle with top taps too: +1, wrapping 10 back to 1 (restoring
[0014](0014-cycle-dials-with-top-button.md) in full — the clamp from
commit `7761dff` is reverted since wrap is how a single button reaches
earlier rows). Hold top selects/enters; the 400 ms threshold and
200 ms dead zone are unchanged.

The bottom button is purely "back" on a tap — not a hold — so leaving
a screen or cancelling an editor takes a single press. Bottom holds do
nothing and its bezel indicator drops the hold-progress arc, keeping
only the back arrow glyph. `transferShutdown()` still runs when the
tap leaves the Transfer screen.
