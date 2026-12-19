#pragma once

#include <stdint.h>

// Whole-cycle sleep ownership: the idle clock, the Auto sleep timeout,
// and the light-sleep / deep-sleep escalation loop. The module knows
// nothing about displays, video, or networking — each subsystem registers
// a suspend/resume adapter (the TransferCatalog pattern from ADR-0010),
// so nothing below this layer depends on anything above it.

void sleepSetup();            // call once in setup()
void sleepSetTimeoutMs(uint32_t ms);  // idle time before sleeping; 0 = never
void sleepActivity();         // "the user did something" — resets the clock
void sleepPoll();             // call each loop(); sleeps when the timeout hits

// Register a subsystem's sleep hooks, in the order they should suspend.
// suspend() runs in registration order; resume() runs in REVERSE order.
// suspend() returning false aborts the whole sleep attempt. stop() may be
// NULL; on escalation to deep sleep each registered stop() runs in suspend
// order before the PMU cuts power. Returns false when the list is full.
bool sleepRegisterSuspend(bool (*suspend)(), void (*resume)(), void (*stop)());
