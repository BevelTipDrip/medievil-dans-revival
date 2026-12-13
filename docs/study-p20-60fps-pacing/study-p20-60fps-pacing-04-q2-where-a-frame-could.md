Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 04

## 4. Q2: where a frame could come out one tick early or late; "tick = cap" at 60

**Under Reflex (the default): nowhere in our code** [code].
- The `release` happens microseconds after `queued` (D:1775-1806).
- The hand-off from release to present is inline: no swap-thread queue, no `if_idle` skip (D:144-147).
- 12.5 / 20.8 ms pairs are 16.67 ± 4.167 ms: one *display* refresh, not one of our ticks (1.04 ms at 960 Hz).
- A tick-quantised error at 960 Hz would show as ±1.04 ms, which matches nothing reported.
- So the alternating pattern points away from the tick [inf].

**Where it could happen in other modes** [code]:
- Standard limiter (Deck preset; `present_limiter=standard`): slots count as reached within half a tick
  (`slot_slack`, D:1543-1544), and `sleep_until` overshoots ~1 ms on Windows (comment D:1811) [inf].
- Precise limiter (`present_limiter=precise`, or the fallback without `VK_NV_low_latency2`):
  - a frame whose slot is past `tick_deadline` either breaks to the next tick (frame waits one tick: D:1789-1790)
    or, with `GOW3_LIMIT_HOLD=1` (set by the preset), holds the thread until the slot (D:1789, 1797);
  - the hold path is exact to the 0.7 ms spin;
  - `next_flip = max(next_flip + period, now - period)` (D:1805) catches up after a late frame (a grid, unlike
    Reflex's minimum interval).
- Uncapped tick pacing (no limit, no Reflex, non-immediate path):
  - each tick releases at most one frame (D:1707-1739);
  - a frame queued just after a tick waits for the next one. That is the classic one-tick-late case; it bounds
    lateness to one tick.

**"tick = cap" at 60 exactly** [code]:
- Without Reflex (Precise / Standard limiter, `present_tick_hz=60`, cap 60):
  - `limit >= vblank_hz` gives 0 (D:1508), so `frame_limit = 0` and `immediate_flips = false` (D:1632, 1639);
  - the tick alone releases one frame per tick (D:1695 `flip_slot = !frame_limit`, D:1707-1738), timed by
    `PreciseWait(next_tick, 700 us)` when the precise tick is on (D:1659-1661: here the precise wait really waits);
  - the guest sees a 59.94 Hz display (tick < 120: D:97 not taken; default refresh);
  - this is the "tick = cap" mode T-P120 found best at 120.
- **With Reflex and a tick at the cap, the cap disappears.**
  - `limit >= vblank_hz` → 0 → Reflex interval 0 (D:1517-1522).
  - But `immediate_flips` stays true because `reflex` is true (D:1632, 1639).
  - Frames go to the driver as soon as they are queued, with no interval: uncapped, apart from VSync / Fifo at the
    refresh and whatever the guest's vblank waits do.
  - **Found: tick = cap is not a valid combination with the Reflex limiter.** The launcher does not prevent it.
    Not reported by the user; noted for the launcher / docs.
- At the default 960 Hz tick with a 60 cap under Reflex, the tick has no pacing role. Its only effect is the guest's
  vblank events and the vblank thread's own CPU work (the tick wait is a no-op on the immediate path: card
  precise-tick, Invariants; D:1660-1665 with 1810-1811) [code].

---
