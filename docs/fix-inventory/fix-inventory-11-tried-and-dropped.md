Part of [fix-inventory](../fix-inventory.md) · section 11

## 10. Tried and dropped

| What | Switch / commits | Why (test) |
|---|---|---|
| L4 re-kick chunks while waiting for host copies | `684cd8f`, reverted `a07f709` | symptom fix for H1; L5 removed the cause |
| Skip the end-of-pipe wait in stale-readback mode | `e384aa1`, reverted `6b86c75` | no FPS gain and torches as black flickering boxes (V2). Do not retry |
| L1 region caches per 16 MiB bucket | `0705e49`, reverted `bc60b8b` | T-L1: no difference (123-125 vs 120-126 FPS) |
| P2 skip the end-of-pipe wait with no readback work | `GOW3_IDLE_EOP_SKIP=1` (opt-in) | T-P2: +2%, but worst frames 29-42 ms vs <= 19 ms |
| O2 / O3 real occlusion query results (completion thread; early submission) | `GOW3_OCCLUSION=1` (opt-in) | correct, up to 63-68% hidden, but cost more than they save while panning (T-O3c); the HZB remap replaced them |
| `r.NumBufferedOcclusionQueries=2` (R4a) | config | heavy view 94 -> 75 FPS |
| W3 `WRITE_DATA` flags written after the deferred fences; W3b flip interrupt likewise | `GOW3_WRITEDATA_DEFERRED=1` (opt-in), `GOW3_FLIP_DEFERRED=1` (opt-in, do not use) | W3 alone moves the wait to the flip, lows worse (T-W3b, T-W3d); W3b deadlocked at boot (T-W3c). Do not use W3b |
| Stage B on a dedicated core | `GOW3_STAGE_B_CORE=1` | T-HZ4h: slow frames unchanged, pacing worse |
| Frames queued 2 | `frames_queued=2` | T-W1, T-Q2, N-15: hurt the lows. N-25: the user found it smoother after the HZB fix and parking; default stays 1 |
| `r.EarlyZPass=0` alone | `fca0d85` | T-Z1 gain was real but the full prepass came from DBuffer decals; replaced by `r.DBuffer=0` + `r.EarlyZPass=1` |
| `rhi.SyncInterval=0`; `t.MaxFPS` / engine frame-rate range as a cap | config | T-L0 no effect; T-Z4, T-Z4c/d: UE4's own cap does not engage in this build |
| Newest-frame mode | `GOW3_NEWEST_FRAME=1` | T-L5 runs 1-3: works, but the present thread's timing kept the wobble; removed from the launcher |
| Tick locked to the display's vblank | `GOW3_VBLANK_SYNC=1` | T-V120s: under VRR there is no steady vblank (~52 FPS, menus 1.7 FPS 1% low) |
| Display times through `VK_KHR_present_wait` | `GOW3_DISPLAY_TRACE=1` | T-V120b: NVIDIA's present wait returns at the present (no information) |
| Limiter wait inside / after `vkQueuePresentKHR` | `GOW3_LIMIT_IN_PRESENT=1`, `GOW3_LIMIT_AFTER_PRESENT=1` | T-F10-T-F12: exact present starts but persistent VRR flicker |
| One clock (tick derived from the limit) v1 and v2 | `GOW3_ONE_CLOCK=1` | T-F14 (grid re-anchored), T-F15 (late tick processing): lows worse, stalls |
| Skip the upload when the pass fast-clears the target; new images where a GPU-written image was freed | `GOW3_CLEAR_SKIPS_UPLOAD`, `GOW3_UNDEFINED_GPU_FREED` (on, harmless) | N-11: 0 hits in MediEvil (t-up3b, t-up4) |
| Single GPU particle pass as a default | `perf_particle_single_pass` | T-0102-4: slow torches and a crypt ember; off since 2026-11-01 |
| `r.Streaming.AmortizeCPUToGPUCopy` (the streaming test called S1 on 2026-10-19) | config | T-S1: did not split the panning bursts |
| FindImage generation-only misses (study item 10) | not built | N-28: 3-9 a frame, under the gate of 50 |
| Dropped on analysis only, not launched (study-frame-cost §4) | not built | mid-frame split submits, Bloodborne-style idle flush, cutting the recorder's 200 us spin, an ObtainBuffer memo, shadow-map backing rename (N-6 premise wrong: 26-34 separate maps), dropping the shadow flushes' global memory barrier |
