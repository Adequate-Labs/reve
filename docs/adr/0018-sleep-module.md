# Whole-cycle sleep ownership moves to a sleep module

Accepted on 2026-12-19.

Sleep behavior was split across two layers: the sketch owned the idle
clock, the timeout table, display off/on, and the post-wake button drain,
while `powerSleep()` in `power.cpp` owned the light-sleep loop — and to
do that it reached upward into `videoPause/videoStop/videoResume` and
`transferShutdown`, so the PMU driver depended on the video and transfer
modules it should sit below.

The new `sleep` module owns the whole cycle behind a narrow seam:
`sleepActivity()`, `sleepSetTimeoutMs()`, and `sleepPoll()` from the
sketch, plus `sleepRegisterSuspend(suspend, resume, stop)` so each
subsystem registers its own hooks — the same registered-adapter pattern
as `TransferCatalog` ([0010](0010-isolate-networking-behind-catalog-callbacks.md)).
Suspend runs in registration order and resume in reverse (display off →
Wi-Fi down → video paused; video resumes → display relights). A `suspend`
returning false aborts the attempt, preserving the old "video worker did
not pause" cancel; the optional `stop` hook exists only for the
deep-sleep escalation, where video stops its worker before the PMU cuts
power. `power.cpp` is now a pure AXP2101 driver: `powerSetup`,
`powerBatteryPercent`, `powerCharging`, and a `powerShutdown()` wrapper
that sleep calls on escalation — the driver never calls up.

Like `buttons.cpp`, the file splits pure and hardware halves behind
`SLEEP_HOST_TEST` so the timeout math and adapter ordering are
host-testable (`test/test_sleep.cpp`). Behavior is unchanged: 300 ms
timer checks for the top button, GPIO0 instant wake, 3-day escalation,
and the post-wake button drain all moved intact.
