Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 25

## 25. Our graphics queue at LOW global priority: the DXGI layer's work runs first (2026-11-29, confirmed)

Build `ebf4c30`, `GOW3_QUEUE_PRIORITY=low` (start-up: "Vulkan: graphics queue global priority Low"), HDR10, 237
cap, same in-level spot, DXGI / Hardware: Independent Flip.

Runs:
- Q1 PresentMon only: `research-data/pm/p20-q1-low-20261129-163905.csv`.
- Q1 with WPR JitterGpu: `pm/p20-q1-low-gpu-20261129-172629.csv` + `wpr/p20-q1-low-gpu-20261129-172719.etl`
  (export `research-data/p20/q1low-110-112.csv`, PID 31296). An earlier save,
  `wpr/p20-q1-low-gpu-20261129-172403.etl`, is not used.

| HDR10, 237 cap, on screen | avg | 1% low | 0.1% low | sd | worst | % > 5.3 ms per 5 s |
|---|---|---|---|---|---|---|
| default priority (02:59, section 17) | 214.3 | 159.6 | 151.2 | 0.372 | 7.65 | 20 18 20 17 9 9 7 8 ... 2 |
| **LOW (Q1, 16:39)** | **226.5** | **209.0** | **188.8** | **0.098** | **5.84** | **1 0 0 0 0 0 0 0 0 0 0 0** |

- msUntilRenderComplete is 2.67 ms (default: 4.28). GPU busy per frame is 4.41 ms (4.67).
- The user: frame rate much more consistent, average higher, HDR now not far from SDR.

GPU timeline (`slow_flips.py`, 2 s each):

| per flip | default (80-82 s, 03:38) | LOW (110-112 s, 17:27) |
|---|---|---|
| layer work (NVIDIA's contexts, wait end -> flip) | 1.97 ms, sd 0.281, 1.5-2.5 | **0.26 ms, sd 0.075** |
| game render on C0 | 4.63 | 4.48 |
| flip interval sd | 0.293 | **0.126** |
| slow flips (> 5.3 ms) | 34 of 425 | **0 of 439** |

**Confirmed:**
- With our queue at LOW, Windows' scheduler runs the layer's copy as soon as our frame is done: ~0.26 ms, as when
  the GPU was idle (119 cap: 0.32).
- The game's render does not get slower.
- The two-peaked on-screen pattern of HDR10 (and of SDR through DXGI) came from the copy sharing the GPU with our
  next frame at equal priority.

Open:
- A same-day baseline (Q0: the same without the switch) to rule out anything else.
- Risk: other processes' GPU work can now get ahead of the game. Check with a browser / video playing, and on SDR
  native and AMD / Deck (on by default only where it helps: NVIDIA + a DXGI-layered present).
- A launcher setting or default is to be proposed after Q0.
- Research on DXGI-layered pacing (present modes, image count, other costs):
  `scratchpad/p20/research-dxgi-layer.md` (pending).

### 25a. Q0, the same-day baseline (18:31, `p20-q0-default-20261129-183112`)

Same exe as Q1 (16:03 build), default priority (no priority line in the log), HDR10, 237 cap, same spot.

| HDR10, 237 | avg | 1% low | 0.1% low | sd | % > 5.3 ms per 5 s | msUntilRenderComplete |
|---|---|---|---|---|---|---|
| Q0 default | 215.9 | 165.5 | 152.6 | 0.255 | 7 3 4 4 4 3 6 5 6 5 6 3 | 4.28 |
| Q1 LOW | 226.5 | 209.0 | 188.8 | 0.098 | 1 0 0 0 0 0 0 0 0 0 0 0 | 2.67 |

**Confirmed on the same day:** LOW priority is worth +10.6 FPS average, +43.5 on the 1% low, +36 on the 0.1% low,
and the 5.3 ms+ frames (3-7% of every 5 s) go away.
