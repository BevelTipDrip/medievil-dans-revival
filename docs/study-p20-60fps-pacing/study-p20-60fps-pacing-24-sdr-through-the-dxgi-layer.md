Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 24

## 24. SDR through the DXGI layer (NVIDIA "Prefer layered on DXGI swapchain", the user's idea; 2026-11-29)

Runs: 237 cap, HDR off, same in-level spot, build `f9d8b62`.
- 15:43: PresentMon only (`research-data/pm/p20-r2-scrgb-20261129-154310.csv`, old tag).
- 15:50: PresentMon + WPR JitterGpu (`p20-sdr-dxgi-20261129-155021.csv`, `wpr/p20-sdr-dxgi-20261129-155109.etl`;
  exports `research-data/p20/sdrdxgi-160-162.csv` and `sdrdxgi-153-155.csv`).
- Both runs: DXGI, Hardware: Independent Flip.

| on screen at 237 | avg | 1% low | 0.1% low | sd | GPU busy / frame |
|---|---|---|---|---|---|
| SDR native (05:10, section 22) | 237.0 | 195.9 | 172.7 | 0.206 | 4.20 |
| SDR DXGI, PresentMon only (15:43) | 219.5 | 204.7 | 160.1 | 0.090 | 4.56 |
| SDR DXGI, with WPR GPU tracing (15:50) | 219.2 | 171.6 | 161.1 | 0.238 | 4.56 |
| HDR10 DXGI (02:59, section 17) | 214.3 | 159.6 | 151.2 | 0.372 | 4.67 |

Share of frames over 5.3 ms on screen, per 5 s window:

| run | per 5 s window |
|---|---|
| HDR10 DXGI | 20 18 20 17 9 9 7 8 7 8 8 8 9 8 8 4 3 4 3 5 5 2 |
| SDR DXGI (15:43) | 0 0 0 0 0 0 1 1 0 0 0 0 |
| SDR DXGI with WPR (15:50) | 10 2 5 0 0 4 0 3 0 3 1 6 |
| SDR native with WPR | 1 0 0 ... |

GPU timeline (`slow_flips.py`, now taking the context ids):
- In SDR the layer runs the same three lockstep contexts from its own thread (29864) as in HDR10.
- Its work per flip averages ~1.9 ms in both modes and both windows. Only the spread differs:

| window | layer work per flip (sd) | flip interval sd | slow flips |
|---|---|---|---|
| calm (153.3-155.3 s) | 1.92 ms (**0.033**) | 0.058 ms | 0 of 437 |
| bad (160-162 s) | 1.90 ms (**0.415**), 1.5 or 2.5 ms | 0.475 ms | 43 of 437 |
| HDR10 (80-82 s, section 19) | 1.97 ms (0.281) | 0.293 ms | 34 of 425 |

**Found:**
1. The DXGI layer costs throughput in SDR too: ~0.36 ms of GPU a frame (237 held natively, 219.5 through DXGI).
2. Its uneven mode (the layer's work alternating ~1.5 / ~2.5 ms against a steady game render) is **not
   HDR-specific**. SDR through DXGI enters it in bursts (here with WPR's GPU tracing running; almost never without).
   HDR10 is in it most of the time.
3. Why the layer's work flips between the steady and the alternating mode is not known. The game's render and
   submission timing are the same in both (C0 4.52 ms, submitted ~1.95 ms ahead, 0.04 ms idle).

Next: the GPU priority test (our queue at LOW so Windows' scheduler runs the layer's copy first): should keep the
layer's work short and steady in either mode.
