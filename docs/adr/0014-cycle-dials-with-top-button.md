# Cycle dial values with the top button only

Accepted on 2026-12-06; supersedes the nudge-direction part of
[0013](0013-adjust-slider-settings-with-buttons.md).

The two-button nudge (top -1, bottom +1) felt clumsy on the dials: going up
meant reaching for the bottom button, and overshooting required counting
down presses. Taps on the top button now increment the preview value and
wrap from 10 back to 1, so a single button covers the whole range. Hold
top still saves and hold bottom still cancels — the tap/hold model from
0013 is otherwise unchanged.
