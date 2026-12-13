Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 14

## 14. F1 run (2026-11-28, `71ccb8d`, GOW3_EARLY_LABEL=1): worse, rejected

The user's five launches from 02:22 to 02:37, a first check of the behaviour by the overlays and on screen (no trace or
PresentMon, by design):
- 1% lows about 50 at 60;
- in the 80s at a 119 cap;
- as low as 150 at 237, with very visible judder when panning;
- flicker arguably worse.

Why (inferred): with Reflex, release(N) follows present(N-1) by ~0.35 ms. Moving the reset from the end of
`Flip(N-1)` to the start of `Flip(N-1)` frees each buffer one flip earlier, still at a present boundary. The
race stays, and the game runs one more frame ahead (card present/early-label).

Lesson: the GPU start of the next frame cannot be moved off the present by moving the label to another vblank-thread
event, because in Reflex mode every such event sits next to a present.

Next, before any other fix: see the GPU timeline (`wpr-session.ps1 -Gpu`, DxgKrnl queue packets) in a stock run.
It shows what the present's GPU work waits behind (our graphics queue, a copy queue, HAGS scheduling), and whether
the race model holds at all. `VK_KHR_present_wait` can't be the gate: on NVIDIA it returns at the present (T-V120b).
