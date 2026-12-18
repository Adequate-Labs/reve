# Button input classification moves to a screen-agnostic module

Accepted on 2026-12-18.

All button logic lived in the sketch: the TCA9554 expander driver,
debounce, the Tap/Hold threshold, and the dead-zone ring math were
tangled with screen policy in one `pollButtons()`. That made the input
rules untestable off-device and hid a real bug — a dead expander killed
both buttons because the poll bailed before reading GPIO0.

The new `buttons` module owns classification only: the expander driver,
the per-button state machine (`buttonsUpdate`, pure and host-testable),
Tap vs Hold timing, and the hold-progress ramp. It always emits Hold at
the threshold; whether a Hold means "select" or must be swallowed is
caller policy, because holding the top button on the playback screen
heads toward a hardware power-off the firmware cannot intercept
([0006](0006-button-actions-fire-on-release.md)). The sketch keeps only
event→action mapping, `hasHoldAction`, and `lastActivityMs`.

A failed or missing expander now degrades gracefully: the top button
reports no events but the bottom button keeps working.
