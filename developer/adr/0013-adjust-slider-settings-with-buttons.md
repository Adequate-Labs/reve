# Adjust slider settings with buttons instead of device rotation

Accepted on 2026-12-06; supersedes [0007](0007-start-rotation-dials-at-midpoint.md).
The nudge directions were superseded by [0014](0014-cycle-dials-with-top-button.md) — top taps now cycle the value +1 (wrapping to 1) instead of top -1 / bottom +1.

Brightness and shake-sensitivity dials were adjusted by rotating the device (accelerometer angle tracking in `motion.cpp`). That interaction was reverted: taps nudge the preview value, hold top saves, hold bottom cancels — matching the tap/hold model used everywhere else in the menus. The dial keeps the same radial UI minus the "Rotate device" hint.

Because taps cost nothing regardless of distance, dials now open at the saved value rather than the midpoint of 5 (the trade-off recorded in 0007 no longer applies). `motionSetup()` remains since shake detection will need the accelerometer; the rotation-tracking poll was removed.
