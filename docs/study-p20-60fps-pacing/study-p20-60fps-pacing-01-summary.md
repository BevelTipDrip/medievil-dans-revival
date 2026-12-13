Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 01

## 1. Summary

**The chain at a 60 cap under the default Windows setup has one software clock** [code]: NVIDIA Reflex's
`minimumIntervalUs` = 16666 us.
- The port's limiter steps aside (`current_limit` returns 0, D:1517-1524).
- The 960 Hz tick never releases a frame. Reflex puts the loop on the immediate path, where a queued frame is taken
  within microseconds (D:1632, 1772-1808).
- The guest's pipeline is held to the present by the display-buffer label: frame N+1's tail cannot finish before
  frame N's present returns (CompleteFlip, D:1167-1169, 1353-1359).

So on our side, nothing can make a frame wait "one tick" or "one slot". A 12.5 / 20.8 ms pattern (frames on a
4.167 ms grid) cannot come from our tick under Reflex [code]. It has to come from one of:
- the display path (VRR at an exact divisor of 240 Hz, or a fixed 240 Hz grid);
- the driver's Reflex sleep;
- late frames from the guest.

**Ranked hypotheses** (section 9):
1. **H1, display path at an exact refresh divisor.**
   - 60 = 240 / 4, the same family as the confirmed "a cap at exactly half refresh flickers" (120 on this panel,
     T-F26 / T-F27).
   - The port has a rule that avoids refresh / 2 (Auto gives 119). Nothing avoids refresh / 4.
   - Two variants:
     - (a) VRR is engaged but the panel or driver misbehaves when the frame time is an exact multiple of the
       4.167 ms scanout;
     - (b) the presentation is not following VRR (composed, or a fixed 240 Hz grid). Then 16.666 ms frames
       quantise to 12.5 / 16.7 / 20.8 ms. The user's NVIDIA-overlay 1% low of ~50 FPS is 20 ms, about one 240 Hz
       refresh late (20.83 ms = 48 FPS).
   - Cheapest test: cap 59 (and 61) against 60.
2. **H2, the Reflex sleep is not exact at low caps.**
   - `lowLatencyMode = true` (S:128), and all our markers sit at the present (S:166, 237-240).
   - The driver's adaptive sleep was already found 0.8-1.0 ms long in the "PRESENT" slow-frame class at 237
     (study-sv-critical-path.md:394).
   - At 60 the GPU idles and downclocks, and with `frames_queued=2` it has work in flight during the sleep [inf].
   - Reflex is a *minimum* interval, so a late present is never caught up. The average then sits just under 60,
     which fits RTSS flipping between 59 and 60 [inf].
3. **H3, late or irregular guest frames, from the guest's view of time at 60** [inf].
   - The guest is told the display is 119.88 Hz (D:95-99).
   - With the present inline, no vblank events fire during the ~16 ms Reflex sleep. The guest sees one vblank
     event per frame, sometimes two (D:1741-1763 run only between flips).
   - The game's `RHIFrameOffsetThread` waits on flip and vblank events (plan-linux-deck.md:816, 835).
4. **H4, timer and scheduling granularity.**
   - It can add up to ~0.5 ms of jitter at most. It cannot make 20 ms frames on its own [code + doc].
5. **H5, hooks in the present** (the RTSS Vulkan layer, the NVIDIA overlay) [inf]: low.

**Capture plan** (section 8): first, settings-only runs with the current build:
- 60 (baseline), 59, 60 with the Precise limiter, 120 / 119, 237;
- optional: 61, G-Sync off, HDR off.

Each run: flip trace + `GOW3_FLIP_TRACE_GPU_READY=1` + WPR. Use `JitterGpu` with DxgKrnl, ideally extended with the
DXGI / Win32k / DWM providers so PresentMon can rebuild display times offline from the ETL; else PresentMon live
beside it. Then a second phase with new trace rows (described in section 8.4, not built):
- Reflex sleep in / out;
- acquire;
- `vkQueuePresentKHR` end;
- vblank events;
- guest event-wait wakes;
- the driver's own per-frame report (`vkGetLatencyTimingsNV`);
- precise-limiter waits with requested vs actual times.

**Data analysed:** none. Question 5 was dropped by the user.

---
