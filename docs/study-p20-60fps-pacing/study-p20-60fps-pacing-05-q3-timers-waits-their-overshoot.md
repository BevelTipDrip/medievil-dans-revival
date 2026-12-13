Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 05

## 5. Q3: timers, waits, their overshoot, and the spins

Process-wide setup [code + doc]:
- `timeBeginPeriod(1)` (compat_win.c:123-127).
- `NtSetTimerResolution(5000)`, 0.5 ms, at the first guest timed wait (runtime_mutex.c:572-583); the log confirms
  0.50 ms.
- Power throttling off, timer-resolution ignoring off (compat_win.c:129-137).

| Wait | Where | Mechanism | Worst-case overshoot | Covered? | On the 60-cap Reflex path? |
|---|---|---|---|---|---|
| Precise tick | D:1660 → `PreciseWait` D:1444-1461 | `CreateWaitableTimerExW(HIGH_RESOLUTION)` to slot − 700 us, then `_mm_pause` spin | the timer wakes on a ~0.5 ms grid (D:1441-1443, T-L5 run 3) [doc]; plus scheduling | yes (700 > 500) | no: slot already passed (precise-tick card) [code] |
| End-of-tick wait | D:1811 `wait_slot(tick_deadline)` | same, 100 us spin (D:1172-1173, 1545) | up to ~0.4 ms late | **no** (100 < 500) | only between flips; delays the next vblank event by ≤ 0.4 ms; never a present [code] |
| AccurateTimer (precise tick off: the user's ini now) | D:1663 `timer.Start()`; common/thread.cpp:230-243, 110-126 | plain `CreateWaitableTimer` | 0.5-1 ms | - | never sleeps on the immediate path: `End()` is not called, so `total_wait` never goes positive [code] |
| Request wait | D:1775 `request_cv.wait_until(tick_deadline)` | libc++ `condition_variable` | notify: immediate; timeout: ms-rounded `SleepConditionVariableSRW` on MinGW libc++ [inf, not checked in this toolchain] | n/a | the wake is by notify, so no pacing effect [code] |
| Slot wait, Precise limiter | D:1797 | `PreciseWait(next_flip, 700 us)` | as the tick | yes | no (Reflex) |
| Standard limiter | D:1799, 1813 | `sleep_until` | ~1 ms+ (D:1811 comment) | no | no |
| **Reflex sleep** | S:160-165 | the driver thread: `NtDelayExecution` then ~0.7 ms `NtYieldExecution` spin; our thread in `vkWaitSemaphores` | `NtDelayExecution` at 0.5 ms resolution: ≤ 0.5 ms, covered by the 0.7 ms spin [doc + inf]; the 0.8-1.0 ms late sleeps at 237 are the driver's choice, not timer overshoot [doc] | probably | **yes: the only timed wait on the path** |
| Present-side waits | P:1024-1050 | high-res timer + 700 us spin, last 0.5 ms under `submit_mutex` | - | yes | no (off) |
| Guest timed waits | runtime_mutex.c:556-600; `compat_sleep_ns` compat_win.c:139+ | `RtlWaitOnAddress` (100 ns units) + 0.5 ms resolution; high-res timer for sleeps | ≤ ~0.5 ms | `GOW3_COND_SPIN_US` default 0 | content timing only (the game thread polls the render thread with 0-1 ms waits, comment runtime_mutex.c:556-560) |

**Conclusion** [code + inf]: on the present path at 60 the only timer that matters is inside the NVIDIA driver.
Its granularity (0.5 ms, set by this process) is below its spin. Timer overshoot can explain sub-ms jitter, not
20 ms frames.

What would break this [inf]: our process losing the 0.5 / 1 ms timer resolution. Windows 11 drops a hidden or
occluded process's request unless throttling is opted out, which the port does. If it were lost, the driver's
`NtDelayExecution` would round to 15.6 ms. That would be catastrophic, not subtle. The WPR `CLOCKINT` count shows
it directly (section 8).

---
