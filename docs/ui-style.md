# UI style reference (extracted from the sketch)

Source of truth: `drawMenu()`, `drawMenuControls()`, `drawVideos()`, `drawSettings()`
in `memory-ornament.ino`, on a 466x466 canvas (`ui`). Update this file when the
firmware drawing code changes; HTML mockups in `mockups/` should follow it.

## Buttons and navigation

In the intended orientation, top is **PWR** and bottom is **BOOT**.
On the video screen a PWR tap opens the menu (a hold heads toward
power-off instead, showing the shutdown warning without entering the
menu). In menus, taps navigate up (top) and down (bottom,
clamping at the ends). Hold top for 400 ms to select/enter; hold bottom to go
back or cancel an open editor. Release PWR after the action: its
hardware long-hold power-off behavior still applies.

PWR reads high on the TCA9554 at I2C address `0x20`, input register 0, bit 4.
Configure bit 4 as input in register 3 and non-inverted in register 2.
BOOT reads low on GPIO0. I2C uses `IIC_SDA` / `IIC_SCL` from `pin_config.h`.
Keep button polling active while waiting for frames and after SD/video setup failure.

The Memories screen (formerly Videos) uses a vertical carousel with photo/video previews and filenames without extensions. Photos and videos use the same Play/Delete actions.
See [Settings](settings-plan.md) for dial behavior and [Transfer](transfer.md)
for the upload screen. Serve HTML interaction studies in `mockups/` over localhost;
follow this spec rather than screenshots of other mockups.

## Palette (RGB565 -> CSS approximations)

| Token      | RGB565 | ~CSS hex | Use                        |
|------------|--------|----------|----------------------------|
| COL_BG     | 0xE75C | #e8eae0  | screen background          |
| COL_CARD   | 0xFFFF | #ffffff  | unselected cards/rows      |
| COL_ACCENT | 0xAEB5 | #b0d5ac  | selected card (sage)       |
| COL_TEXT   | 0x31A6 | #333430  | labels, dark gray          |
| COL_MUTED  | 0x8C51 | #8c8c8c  | values, titles, muted text |
| progress on| 0x4C8E | #4f9170  | filled hold-progress dots  |
| progress bg| 0xCEB9 | #d1d7cc  | empty hold-progress dots   |
| glyph      | 0x32E9 | #37574a  | check / arrow strokes      |

Font: FreeSansBold 10pt bitmap font. Text sizes 1-2. Titles centered, muted.

## Controls indicator (right edge)

- Hold progress = a **continuous curved bar hugging the bezel**, drawn as
  radius-2 px dots spaced 0.5deg apart (they merge into a solid ~4 px stroke)
  on a 216 px-radius circle. Both buttons have hold actions: top's bar
  spans -41deg to -16deg, bottom's 16deg to 41deg (screen coords, 0deg =
  3 o'clock, +y down). Each bar fills dark (`0x4C8E`) from the outer end
  as the hold progresses; idle is `0xCEB9`.
- Glyphs are thin 3-stroke line drawings, **no enclosing circle**:
  - top (y=135): a check mark (shown wherever hold-select applies)
  - bottom (y=331): a left arrow ("back"); shown on every menu screen
    since hold-bottom always goes back
- Vertical strip x=390..453 is cleared to COL_BG before redrawing; content
  should keep clear of x > ~388.
- Shutdown warning: while PWR stays held past the select threshold toward the
  ~3 s hardware power-off, the screen dims to ~45% (blended from a
  framebuffer snapshot taken at the threshold) and a countdown ring
  (r=76, 4 px dots) fills red `0xB2A8` clockwise from 12 o'clock over a
  `0x630C` track, with "Powering off..." (size 2, y=222) and
  "release to cancel" (size 1, y=258) centered. Releasing repaints the
  screen.

## Layout

- Menu screen: title "Menu" at y=112 (size 1); 3 pills, 268x59 r=29, x=99,
  y = 151 + i*73.
- Memories screen: title "Memories" y=55 (size 2); carousel cards 310x92 r=20, x=78,
  y = 85 + (offset+1)*100; 80x80 rounded preview left, filename text at x=180.
- Settings screen: title y=45 (size 2); up to 4 rows 300x56 r=20, x=83
  (centered: 83 px padding each side, clears the icon strip), y = 90 + i*62;
  label left at x=97, value right-aligned ending at x=368. The list scrolls
  past 4 rows; chevrons in the left margin (x 62-74, up at y 218-224, down at
  y 252-258) mark more rows above/below.
  Rows in order: Brightness, Playback, Auto sleep, Shake to play, Shake
  Sensitivity. There is no shake-to-wake setting; either button wakes auto-sleep.
- Option submenu (enum settings): title y=80 (size 2); up to 4 pills 240x48
  r=24, x=113, 60 px pitch, the visible group kept vertically centered;
  same scroll + left-margin chevrons when the option list is longer.
- Battery footer (every menu screen, drawn by `drawMenuControls`; not shown
  during playback): 26x13 r=4 battery glyph + % label centered as a group at
  y=415; fill width = 20 px * level, `0x4C8E` (or COL_TEXT at <=20%), nub is a
  3x5 rect at +27. "Charging" replaces the % on USB, with a thin 0x32E9 bolt
  drawn over the icon. Band x=160..306 is cleared to COL_BG before redrawing.
  Hidden when the PMU reads -1.
- Radial value dial: center (233, 233), radius 150 px, 3 px stroke radius,
  spanning 135deg to 405deg; rightmost pixel is x=386, clear of the controls strip.
- Physical buttons: PWR (top, ~2 o'clock, -30deg) and BOOT (bottom, ~4 o'clock,
  +30deg) on the right edge — the arcs/glyphs sit beside them.
