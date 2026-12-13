Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 18

## 18. 237 heavy frames: more work, and only when the GPU is saturated (2026-11-28)

The 237 run split by frame (`scratchpad/p20/gpu_frames.py`):

| on screen | n | GPU busy | GPU start vs present |
|---|---|---|---|
| <= 4.8 ms | 21,032 | 4.57 ms | -0.35 ms |
| 5.3-6.0 ms | 1,489 | 5.64 ms | -0.76 ms |

- corr(on-screen interval, GPU busy) is +0.915. The slow frames are extra GPU work (~1.05 ms, one discrete chunk),
  not a late start.
- The heavy frames (8.5%) come ~18 times a second at irregular spacing (15-30 or 40-70 ms). They lock to no fixed
  period (16.7 / 33 / 42 / 50 ms: phase locking <= 0.06).

119 cap, overlays off, release build (03:18; PresentMon `research-data/pm-p20-nooverlay-119.csv`, the user's idea):
- on screen: average 119.0, 1% low 117.3, 0.1% low 116.5, sd 0.044 ms, worst 8.73 ms;
- GPU busy per frame: 4.5 ms 2.1%, 4.75 ms 82.3%, 5.0 ms 15.5%, max 5.17 ms, **no frame above 5.27 ms (237:
  2,011 of 23,575)**.

So **the extra ~1 ms chunk only exists when the GPU is saturated**: it is not occasional game work (that would show
at 119 too, absorbed by the headroom). Something about running the GPU back to back adds it.

Inferred candidates:
- queueing / overlap between consecutive frames;
- our stage B feeding the GPU just in time (GPU start 0.38 ms before the present at 237, 8.1 ms at 119);
- clock behaviour under full load.

Next: the GPU profiler at 237 (dev build, `GOW3_GPU_PROFILE=1`, `GOW3_GPU_PROFILE_SLOW=1.15`), which passes grow
in the heavy frames.

Chart of all four runs: `research-data/p20/p20-runs.png`.
