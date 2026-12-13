Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 19

## 19. GPU profiler run (dev, 03:29) and the WPR GPU timeline at 237 (03:37-03:41)

**GPU profiler (dev build, `GOW3_GPU_PROFILE=1`, `GOW3_GPU_PROFILE_SLOW=1.15`): inconclusive.**
- In the standing minute it found no slow scene parts.
- It profiled only ~72 scene frames a second of ~214: its 4-slice ring skips frames whenever the GPU is 3+ frames
  behind, which is exactly the saturated case.
- It also ends render passes for its timestamps.

**WPR `JitterGpu`:**
- Files: `research-data/wpr/p20-gpu237-20261128-034008.etl` (1.5 GB, 03:38:32-03:40:10), PresentMon
  `research-data/pm-p20-gpu237.csv`, flip trace `flip-trace-20261128-033706.csv`.
- Release build, 237 cap, overlays off, standing still.
- Exports: `research-data/p20/gpu237-60-62.csv` and `gpu237-80-82.csv` (2 s each).
- Scripts in `scratchpad/p20`: `gpu_packets.py` (DxgKrnl QueuePacket start/stop per context, HAGS), `order_test.py`,
  `slow_flips.py`.

The game's GPU contexts per frame (packet types: 0 render, 4 wait, 5 signal, 7 flip):
- C0 `...769890`: a wait, one large render packet of ~4.6 ms (the game frame), two tiny renders. Submitted
  ~0.2 ms after each present.
- C1-C3 `...a34750 / a35670 / a33c50`, in lockstep: a wait for C0's frame to finish, then two render packets
  (~0.3-0.5 and ~1.2 ms). Submitted 0.2-0.0 ms before the present call. They run alongside C0's next frame.
- C6 `...f4016190`: a wait for C1-C3, then the flip (type 7).
- `...77e00`: one 0.07 ms render per present, right after the present call.

| per flip (60-62 s; 80-82 s the same within 0.03 ms) | slow flips (> 5.3 ms, 35) | normal (<= 4.9 ms, 389) |
|---|---|---|
| game render on C0 | 4.67 | 4.63 |
| C0 idle before it | 0.04 | 0.04 |
| C1-C3 work after it | **2.43** | **1.92** |

- corr(flip interval, change in C1-C3 work from the previous flip) = **+0.965**.
- C1-C3 work spread: 1.5-2.5 ms (0.25 ms bins 1.5:53 1.75:103 2:136 2.25:94 2.5:39).
- The single-frame idea that the next frame's earlier submission causes it was checked over all 426 flips and is
  **refuted**: 34 of 35 slow flips had the C1-C3 work submitted first.

**Found:** at a saturated 237 cap the game's render is steady. The jitter is the GPU work between the game frame and
the flip (C1-C3), which runs alongside the next game frame and takes 1.5-2.5 ms depending on how it shares the GPU.
With headroom (119), the work after the present takes 0.32 ms (PresentMon msUntilRenderComplete).

Open: what C1-C3 is.
- The port creates one graphics VkQueue (`vk_instance.cpp` ~515, `queueCount` 1) plus the compute readback queue.
  So work running alongside C0 on three lockstep contexts is probably not all ours.
- Candidates: NVIDIA's DXGI present layer (`VK_LAYER_NV_present`, "Vulkan present method: layered on DXGI") copying
  into its DXGI buffers, or our presenter's blit / overlay.
- Discriminating checks: NVIDIA Control Panel "Vulkan/OpenGL present method" = Prefer native, and our built-in
  overlay off.
