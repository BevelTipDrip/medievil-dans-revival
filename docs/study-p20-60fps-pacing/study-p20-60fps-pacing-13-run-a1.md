Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 13

## 13. Run A1 (2026-11-28 01:35-01:41, 60 cap, Reflex, VSync on, VRR, HDR, frames_queued=2)

Files:
- PresentMon `research-data/pm-p20-a1.csv` (6,705 presents, PM t 10-122 s; Hardware: Independent Flip, tearing
  allowed, SyncInterval 0);
- flip trace `user/logs/flip-traces/flip-trace-20261128-013517.csv` (with gpu_ready rows);
- WPR `research-data/wpr/session-20261128-014000.etl` (Jitter profile: no GPU queue events; saved 01:40:00.97).

Scripts: `scratchpad/p20/pm_stats.py`, `scratchpad/p20/flip_overlap.py`.

| PresentMon | sd | p99 | max | 1% low | 0.1% low | lag-1 |
|---|---|---|---|---|---|---|
| msBetweenPresents (our presents) | 0.019 ms | 16.71 | 17.12 | 59.69 | 58.92 | -0.36 |
| msBetweenDisplayChange (on screen) | 0.366 ms | 18.06 | 19.83 | 53.34 | 51.08 | -0.51 |

- msUntilRenderComplete (present call to the end of the present's GPU work): p50 0.37, p99 1.68, max 3.81 ms.
  msUntilDisplayed follows it (p50 0.47, p99 1.94, max 3.87).
- msUntilRenderStart: -16.30 ms (p50). The process's GPU work for a frame starts 0.37 ms after the previous
  present.
- Flip trace (after 240 s):
  - present_start intervals: sd 0.010 ms, max 17.06;
  - gpu_ready(N): 11.6-12.4 ms before present_start(N);
  - gpu_ready(N+1): 4.4-5.2 ms after present_start(N), in every one of 5,644 presents;
  - submit(N+1) (the game registers the flip): ~16 ms before present_start(N).

**Found:** the uneven pacing on screen is not in our presents (flat to 0.02 ms). It comes between the present and the
display: the present's GPU work (the driver's present-time copy, ~0.3 ms) sometimes finishes up to 3.8 ms late.

Mechanism (inferred from code plus these numbers, not yet seen on a GPU timeline):
- Frame N+1's whole GPU stream waits on its display buffer's label.
- `CompleteFlip(N)` resets the previous buffer's label right after present N (driver.cpp:1353-1359).
- So every frame's 4.5 ms of GPU work is released at the very instant the previous frame is presented, and races
  the driver's present work on the GPU. The GPU then idles for ~12 ms.
- At 237 FPS the GPU is busy all the time, so the present always queues behind about the same amount of work: small,
  steady variance (inferred).

This is H2/H3 territory but neither as written: the cause is the label release coupled to the present, with Reflex
or not.

Next:
- A GPU timeline (wpr-session.ps1 -Gpu, JitterGpu, DxgKrnl queue packets) to confirm the race.
- Candidate fix F1 (proposed, not built): reset the old buffer's label when the next flip is released (its contents
  were copied to the swapchain long before), not at flip completion. The frame's GPU work then runs right after the
  previous one instead of on top of the present.
