#pragma once

// Call first in setup(). If this boot was caused by the deep-sleep
// (escalation) timer, powers the board off through the AXP2101 and never
// returns.
void powerCheckEscalation();

// Video/SD and WiFi stopped, then chip sleep (esp_deep_sleep). Never
// returns. Caller puts the display to sleep first (gfx->displayOff()).
// shakeWake: also arm the QMI8658's wake-on-motion on INT2 (GPIO21).
// Wake: BOOT button (GPIO0, low), the INT2 shake pin if armed, or the
// deep-sleep escalation timer.
void powerSleep(bool shakeWake);
