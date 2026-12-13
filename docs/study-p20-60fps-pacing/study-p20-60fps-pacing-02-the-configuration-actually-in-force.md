Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 02

## 2. The configuration actually in force

`medievil.ini` [ini] (read only; it changes between runs, so re-read it before any launch):

| Key (line) | Value | Effect |
|---|---|---|
| `vsync` (44) | 1 | Fifo (run log: "Swapchain: VSync on (Fifo)") |
| `fps_limit` (45) | **237 now**; the user switches to 60 in game | the last run started at 16666 us, then 8403 / 8333 / 7092 / 4219 us |
| `frames_queued` (51) | **2** (default 1) | stage B waits for the flip two back (P:704-716) |
| `engine_fps` (53), `present_no_frame_caps` (71) | 240, 1 | UE4 bound 1000: no engine cap |
| `present_inline` (72) | 1 | present on the vblank thread (`GOW3_PRESENT_THREAD=0`) |
| `present_precise_tick` (75) | **0 now** (default 1) | the 23:55 run log still says "precise vblank tick (spin 700 us)", so it changed after that run (ini saved 23:57) |
| `present_tick_hz` (78) | 960 | the guest is told 119.88 Hz (D:95-99) |
| `present_mode` (79) | auto | follows `vsync` |
| `present_limiter` (81) | reflex | `GOW3_REFLEX=1`, `GOW3_REFLEX_SLEEP_BEFORE_PRESENT=1`, `GOW3_PRECISE_LIMIT=1`, `GOW3_LIMIT_HOLD=1`, `GOW3_PRESENT_PRIORITY=1` (GO:661-666) |
| `display_vrr` (82) | 1 | auto limits use the VRR offsets |
| `hdr_output` (197) | 1 | HDR10 swapchain (A2B10G10R10 / ST2084), guest in PQ |
| `deck_*` (122-131) | all 1 | 7 apply on Windows (memory: the tested baseline) |
| `present_precise_limit` (73) | 1 | legacy key, not in `PRESENT_FLAGS`, ignored [code GO:654-658] |

`extra-env.txt` [ini]: every line is commented out. Player defaults, no extra switches.

Last run log (`run-20261127-235501`) [doc]:
- "1 ms timer resolution" (compat_win.c:123-127);
- "condition variable timeouts to 100 ns, timer resolution 0.50 ms" (runtime_mutex.c:572-583);
- "vblank thread priority time-critical, MMCSS Games (high)";
- "NVIDIA Reflex (VK_NV_low_latency2) enabled";
- the guest registers **2 display buffers**;
- implicit layers installed: VK_LAYER_RTSS, NV present, Steam, OBS and others (whether each is active depends on
  its own enable rules).

**Ask the user:**
- Is precise tick off on purpose for the next session?
- Which overlay shows the 1% lows and the jittery graph? The NVIDIA overlay and RTSS measure different things (see
  8.3).

---
