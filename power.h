#pragma once

// Call first in setup(). If this boot was caused by the deep-sleep
// (escalation) timer, powers the board off through the AXP2101 and never
// returns.
void powerCheckEscalation();

// Call early in setup(), after powerCheckEscalation. If this boot was a
// wake-on-motion on GPIO21, demands a sustained shake before continuing;
// on failure it re-arms WoM and re-sleeps without ever returning.
void powerVerifyMotionWake();

// Video/SD and WiFi stopped, then chip sleep (esp_deep_sleep). Never
// returns. Caller puts the display to sleep first (gfx->displayOff()).
// shakeWake: also arm the QMI8658's wake-on-motion on INT2 (GPIO21).
// Wake: BOOT button (GPIO0, low), the INT2 shake pin if armed, or the
// deep-sleep escalation timer.
void powerSleep(bool shakeWake);
