Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 27

## 27. R2 step 1: where the game thread's frame starts (wait trace, 2026-11-29 19:09)

Run: dev build (`medievil-runtime-dev.exe` 2026-11-28 03:13), 119 cap, in-level, ~30 s still then ~30 s panning,
frame trace `flip-trace-20261129-190902.csv`, `GOW3_WAIT_TRACE` (waits >= 0.5 ms) to
`research-data/p20/wait-trace-r2-20261129.csv`. Scripts: `scratchpad/p20/wait_rates.py`, `main_episodes.py`,
`episodes_vs_flips.py`.

- The main thread (UE4's game thread) has **no single once-per-frame wait**. Its long waits are all
  `cond_timedwait` at `guest+0x70df3a`: 635 a second, mean 1.05 ms, 67% of its time.
  - This is the guest's generic condition-wait wrapper; the pool threads use the same site.
  - It fits UE4 waiting for the render thread in 1 ms slices (`GTimeToBlockOnRenderFence` = 1 ms) [inference].
- Grouped into back-to-back runs (gap <= 0.3 ms): 177 runs a second, about 1.5 per frame. Run ends per frame
  (flipdone to flipdone): one run 4,026 frames, two 2,631, three 421.
- **One class of runs ends at a fixed phase:** 1.0-2.0 ms after the guest's flip registration (`submit`), 6,189 of
  10,598 ends. That is the first run end after each flip: median 1.65 ms after flipdone (p10 0.82, p90 2.20).
  The other runs end anywhere 4-8.5 ms into the frame (mid-frame task waits).
- **Found, the anchor for R2:** the game thread's frame starts when its wait loop at `guest+0x70df3a` ends for the
  first time after a flip submit (the render thread has taken the previous frame). [Inference from timing; the
  guest code at that site is not yet read.]

R2 design (proposal, not built):
- R2a, markers: in the `cond_timedwait` HLE, on the main thread, at a successful (signalled, not timed-out)
  return from this site, and only for the first such return after a flip submit:
  - SIMULATION_START for the next frame ID;
  - SIMULATION_END at the game thread's next hand-off. Candidates: the next entry into the wait loop, or the
    render thread's frame begin.
  - RENDERSUBMIT_* from stage A as in R1.
- R2b, the sleep: Reflex's `vkLatencySleepNV` called at that point, before the HLE returns to the game thread,
  instead of before the present. The game thread then starts each frame when Reflex wants it to, as Reflex is
  designed.
