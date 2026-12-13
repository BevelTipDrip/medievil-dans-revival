Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 17

## 17. 237 cap, overlays off (2026-11-28 02:59)

Files: PresentMon `research-data/pm-p20-nooverlay-237.csv`; chart of all three runs
`research-data/p20/p20-runs.png`. At 60 with the overlays off, the user saw only one flicker.

The cap was not reached: the run averaged 214 FPS and the GPU was busy ~4.67 ms a frame (msGPUActive = the frame
interval), so it was **GPU-bound, not a headroom case**.

| after t = 20 s | average | 1% low | 0.1% low | sd | worst |
|---|---|---|---|---|---|
| on screen | 214.3 | 159.6 | 151.2 | 0.372 ms | 7.65 ms |
| presents | 214.3 | 175.5 | 164.9 | 0.229 ms | 7.20 ms |

- Each frame's GPU work starts ~0.38 ms before its present and ends ~4.3 ms after it (msUntilRenderStart -0.38,
  msUntilRenderComplete 4.28). The display follows the GPU's per-frame time, so the on-screen spread is the spread
  of GPU work per frame.
- That spread is two-peaked: on-screen 4.5 ms for 19,596 frames and 5.5-6.5 ms for 2,000.
- Not overlay-related, not the 60-cap mechanism: some frames cost the GPU ~1.5 ms more than others.

Open: which frames cost the GPU more, and why. Needs gpu_ready rows or the WPR GPU profile in a GPU-bound spot.
