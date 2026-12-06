#pragma once

// Call first in setup(). If this boot was caused by the deep-sleep
// (escalation) timer, powers the board off through the AXP2101 and never
// returns.
void powerCheckEscalation();

// Video/SD and WiFi stopped, then chip sleep (esp_deep_sleep). Never
// returns. Caller puts the display to sleep first (gfx->displayOff()).
// Wake: BOOT button (GPIO0, low) or the deep-sleep escalation timer.
void powerSleep();
