Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 10

## 10. Other findings on the way (found, not acted on)

- **Found:** tick = cap combined with the Reflex limiter removes the cap (section 4: Reflex interval 0 but
  `immediate_flips` stays true, D:1508, 1517-1524, 1632). The "tick = cap" rule from T-P120 holds only for the
  Precise / Standard limiters.
- **Found:** `present_precise_tick` changed between the user's last run (23:55: on) and the ini saved at 23:57
  (off). Check with the user before the next session which they want.
- **Found:** `frames_queued=2` in the user's ini (default 1). It is part of the tested state for the user, but it
  changes how much GPU work is in flight during the Reflex sleep (H2). Keep it fixed across A1-A8, and test it
  alone in A9.
- **Found:** `present_precise_limit=1` (ini line 73) is a dead key (not in `PRESENT_FLAGS`).
