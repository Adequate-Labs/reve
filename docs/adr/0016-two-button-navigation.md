# Two-button navigation: top up, bottom down, holds for select/back

Superseded by [0019](0019-top-only-navigation-redux.md) — navigation
returned to the top button alone and back returned to a bottom tap.

Accepted on 2026-12-17; supersedes
[0015](0015-top-only-navigation.md).

The top-only scheme made every traversal one button and removed the
up/down split, but in practice reaching a row just above the selection
meant cycling the whole list, and "back" being the only bottom gesture
wasted the second button. Taps now navigate in both directions again:
top tap moves up, bottom tap moves down (wrapping) in menus, settings,
option submenus, the video carousel, and the Play/Delete submenu.
Dials regain two-direction nudging too: top -1, bottom +1 — partly
reverting [0014](0014-cycle-dials-with-top-button.md).

Back moves from a bottom tap to a bottom hold, mirroring hold-top
select, so accidental taps can't leave a screen. Both bezel arcs are
restored: top spans -41°..-16°, bottom 16°..41°, each filling dark as
its hold progresses. The hold threshold drops from 700 ms to 400 ms.
