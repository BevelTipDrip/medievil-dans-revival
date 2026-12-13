Part of [plan-frame-pacing](../plan-frame-pacing.md) · section 06

## CPU oscillation, waits and hitches: trace cpu-osc-1 (2026-10-25)

Trace `research-data\wpr\cpu-osc-1.etl` (WPR full CPU profile, recorded by the user during gameplay with fights; 4K
borderless, Reflex limiter, 119 cap, engine Unlimited; game log `user\last_run.log`: worst frames 36 / 57 / 75 ms).
Exported with `xperf -tle -tti -i ... -symbols -a dumper -stacktimeshifting` (8.7 GB; `_NT_SYMBOL_PATH` =
`research-data\symbols-game;srv*C:\symbols*...`), filtered with grep to the game's samples and all CSwitch /
ReadyThread records. New tools: `research/tools/etw_gaps.py` (longest off-CPU stretches of chosen threads, wait
reason, readying thread), `research/tools/etw_locks.py` (kernel lock waits by the process that released them).

- **No 1 s rhythm in the game's CPU.** 0.1 s slices: 4.6 cores falling slowly to 2.5 with the scene, smooth within
  every second; sleep / yield spinning a steady ~0.2 core. System-wide per second: nothing oscillates either
  (background: MSI Afterburner a constant 0.22 core, short sqlservr / VS Code / Visual Studio bursts). The 10-27%
  swing seen in the overlay is not in the trace's 1 kHz samples **[V]**; a measurement artefact of the monitor is
  likely **[I]**.
- **The hitch: MSI Afterburner's GPU polling.** The only long stall (33 ms at 10.63 s) starts in stage B
  (`gow3:DrawRec`) switching out on `WrResource` (a kernel resource lock), readied by `MSIAfterburner.exe`; the
  recorder, the present thread and UE4's RHI / render threads wait behind stage B. Afterburner's thread at that moment:
  its window timer -> `RTHAL.dll` -> `nvapi_impl.dll` -> `NtGdiDdDDIEscape` -> `DXGADAPTER::DdiEscape` ->
  `nvlddmkm.sys` (its hardware monitoring through NVAPI driver escapes) **[V]**. In 20 s: 11 such waits, 62 ms in
  total (33, 5.1, 4.1, 3.9, 3.9, 3.1, 2.6, 2.4, 1.8, 1.1, 0.8 ms), all but one in stage B; no other process causes a
  lock wait over 0.7 ms **[V]**. **The blocked call** (the stack of stage B's switch-in, which xperf gives to the
  thread switched in): `BufferCache::EnsureResident` -> `vk::Device::allocateMemory` -> `nvoglv64` ->
  `D3DKMTCreateAllocation` -> `DXGDEVICE::CreateAllocation` -> `nvlddmkm` -> `ExAcquireResourceSharedLite`: a GPU
  memory allocation waiting for a driver lock that Afterburner's escape held **[V]**. (Stage B's first sample after
  the wait, at the `stream_class` insert in `ObtainBuffer`, is only where it was next; the heap-growth guess in the
  first version of this note was wrong.)
- **Stage B calls the GPU driver's memory manager during gameplay:** in the trace, 254 stack records of stage B
  inside `D3DKMTCreateAllocation` (88) or `D3DKMTDestroyAllocation2` (166), in bursts (69 and 41 in single seconds)
  **[V]**. Creates: buffer arenas made resident on first use, one `vkAllocateMemory` per new block range
  (`EnsureResident`). Destroys: `TextureCache::DeleteImage` -> `~UniqueImage` -> VMA `FreeVulkanMemory` (VMA frees
  a memory block once empty) **[V]**. Each takes the driver's lock, so any GPU monitor's polling (NVAPI) can stall
  stage B, and the calls themselves are kernel round trips.
- **Confirmed by the user (run `t-c1-no-afterburner`, Afterburner closed, RTSS alone):** 0.1% and 1% lows higher, no
  recurring frame time spikes on the graph.
- **The user, 2026-10-26, heavier area, uncapped, Afterburner closed, with T-M1 and the earlier fixes:** 0.1% lows
  ~170 FPS, average 200+; "MSI was dragging down performance quite a bit" (the lock waits throttle stage B, not
  only the 33 ms hitches).
- **Spinning / waiting that costs CPU:** the recorder (`gow3:VkRecorder`, 0.48 core) spends 58% of its samples in
  its own pre-sleep spin (`Scheduler::RecorderThread`: 200 us of `pause` after every chunk on >= 12 hardware
  threads, upstream 2026-09-25, never measured here) **[V]**; stage A ~17% in `Sleep(0)` / yield; NVIDIA's own
  Reflex pacing thread (starts in `nvoglv64.dll`, `NtDelayExecution` loop) 0.13 core. The `gow3:DrawPrep0-7`
  workers ~0.06 core each with ~40% in the kernel and ntdll (waits) **[V]**.
- **The intro movie decodes during gameplay:** `gameintro.mp4` (197 s) is started at 7.35 s and never stopped or
  closed (the logo movie is); `shadPS4:AvVideoDecoder` used ~0.2 core throughout the trace, much of it page faults /
  page zeroing (new frame memory per frame) **[V]**. The decoder only runs while the game takes frames, so the game
  keeps the player running after the intro is skipped, until the movie's end **[I]** (to confirm with the capture's
  time after launch).

Next: (1) done: confirmed without Afterburner; (2) keep the driver's memory calls off stage B: buffer residency in
larger pre-made chunks or from a pool filled ahead on another thread, and image memory freed on a worker (or empty
VMA blocks kept for reuse); (3) the recorder spin as a switch (200 / 20 / 0 us), CPU and pacing compared; (4) the
intro movie: in `t-c1` it was started at 14.9 s and again never stopped; the user played well past its 197 s in the
traced run, so it plays the whole session or restarts: confirm, then stop the decode once the game stops showing it.

### T-M1: intro movie suspended at the level change (2026-10-26, launched by Claude with the user's go; log `data/t-m1-movie-suspend.log`)

Study: [study-intro-movie.md](../study-intro-movie.md) (the game plays both movies on one persistent UE4 MediaPlayer; the
only Stop/Close is in its AvPlayer object's destructor; the skip only ends the widget and opens the next level, so
the hidden intro kept decoding for 197 s). Change: `src/level_hook.h` redirects the call to
`UGameplayStatics::OpenLevel` in the Blueprint native `execOpenLevel` (0x290eeda, byte-checked) through a stub to
`medievil_level_change` -> `AvPlayer::SuspendPlayersForLevelChange`: every player still playing gets its source's
pause flag only (no state change, no event). `GOW3_MOVIE_SUSPEND=0`: off.
- Log: hook installed; the skip opened a level at 15.9 s and suspended `gameintro.mp4` at 187 frames; its frame count
  never moved again; the game itself called `Stop -> 0` at 206.9 s (its own clock reached the end), as predicted
  **[V]**. (Later level changes at 55 s and 121 s found the same player again; already-paused players are now
  skipped.)
- Image uploads: ~90 MiB/s for ~200 s before (T-U1); now 0-5 MB/s from ~5 s after the skip (ordinary streaming), the
  whole session **[V]**.

### Stage B's GPU memory calls moved off it (2026-10-26, launched by Claude with the user's go)

- **Step 1, image memory released on a worker** (`texture_cache/image.cpp` `ImageReleaser`, thread `gow3:ImageRelease`;
  `GOW3_IMAGE_RELEASE_THREAD=0`: inline as before). `UniqueImage::Destroy` queues `vmaDestroyImage` (VMA frees an
  empty shared block with `vkFreeMemory`); an allocation that fails drains the queue and retries; the instance drains
  it before `vmaDestroyAllocator`. Trace `img-release-1` (Afterburner on, `t-ir1-image-release.log`): lock waits on
  Afterburner 11 / 62 ms / max 33 ms -> 1 / 1.5 ms (a driver thread, not stage B); stage B in
  `D3DKMTDestroyAllocation2` 166 -> 0 (frees on the worker 33, stage A 8) **[V]**. A/B without Afterburner
  (`t-ir2-release-off.log`): heavy-area windows the same within noise (FPS 194 / 195, p99 6.9 / 6.6 ms); the user saw
  no real difference (0.1% lows 80s on vs high 90s off in one fight, likely run to run).
- **Step 2, buffer residency from a pool** (`buffer_cache.cpp` `ResidencyPool`, thread `gow3:Residency`;
  `GOW3_RESIDENCY_CHUNK_MB`, default 32, 0: one allocation per call as before). Resident blocks are never released,
  so `EnsureResident` takes pieces of 32 MB chunks in order (a range across a chunk end becomes two binds); the worker
  allocates the next chunk at half use. `t-rp1-residency-pool.log` (Afterburner ON): 21 chunks, all but the first
  allocated ahead, none on demand **[V]**; heavy-area windows FPS 193 (min 190), p99 6.84 ms, the same as the
  Afterburner-off runs. Trace `residency-1` (ring, 22:25:25-22:26:58): Afterburner lock waits 3 / 1.9 ms; the 321 ms
  stall is the Load Game dialog and level load (22:25:31-32); in the fight, a ~300 ms run of 7-9 ms frames was paced
  by NVIDIA Reflex's sleep (present thread readied by the driver's pacing thread, stage A waiting on presents):
  GPU-bound or GPU-busy, not a CPU stall **[V]** pattern, **[I]** cause. The user: the GPU's "usage" may not be real
  load (seen before); next: the frame trace (`gpu_ready`) and `GOW3_GPU_PROFILE` on the dips.

### N-1: Nsight Systems, GPU busy vs working hard in the fight (2026-10-27, launched by the user; report `research-data\nsys\nsys-fight-1-1.nsys-rep`, log `data/nsys-fight-1.log`)

Setup (`run-game.ps1 -Nsys`, Nsight Systems 2026.5.1, admin): Vulkan trace (per-command-buffer GPU ranges), GPU
metrics `ad10x` at 20 kHz, GPU/CPU context switches; 8.5 s from just before a big fight (01:14:44.354 session start).
Getting there: Nsight's Vulkan layer jumps to a null pointer at `vkGetPhysicalDeviceToolProperties` (boot crash;
skipped by `GOW3_SKIP_TOOL_INFO=1`, set by `-Nsys`); its WDDM trace hangs `nsys stop` forever (found with
`research/tools/nsys-bisect.ps1` on a dummy program; dropped); its own hotkey never reached the game (the script holds
F9 itself and runs `nsys start` / `nsys stop`). Reflex off for this run (precaution, not a cause). Tracing overhead
is high (median frame 6.4 ms vs ~5 ms normally; the profiler thread ~9 ms on-CPU per frame).

Result (subagent with Nsight's analysis skill: bounded SQL per present-to-present frame; method and queries in the
session scratchpad `nsys-analysis/frames.sql`): **in the fight's dips the GPU works hard, it is not just busy [V]**.

| Per frame (mean) | Ordinary (n=271) | Slow >= p95 (n=66) |
|---|---|---|
| Frame / GPU workload / GPU idle ms | 6.40 / 5.71 / 0.69 | 10.19 / 9.88 / 0.31 |
| Pipeline binds | 1,933 | 2,411 |
| Stage B (`gow3:DrawRec`) in vkWaitSemaphores ms | 0.13 | 2.58 |
| GR Active / SMs Active / SM Issue % | 85 / 64 / 30 | 94 / 77 / 43 |
| Pixel warps in flight (per cycle) | 26 | 44 |
| DRAM read / write % | 12 / 12 | 8 / 8 |
| GPC clock | 2.69 GHz | 2.65 GHz |

- The slow frames are one ~1 s stretch (01:14:45.1-46.1): ~25% more draws, ~2.7x the pixel-warp time; the gap
  between GR and SM active does not grow (21 -> 17 points), memory traffic falls. Extra pixel shading (effects /
  overdraw at 4K), probably latency-limited (high occupancy, issue 43%, low DRAM) **[I]**: per-pass attribution needs
  Nsight Graphics GPU Trace.
- Not the cause: sparse binds (17 in the stretch, 49-142 us CPU each; their GPU time is not in the trace), other
  processes on the GPU (explorer.exe, 0.05-2 ms about once a second), memory allocation (2 calls in the capture),
  clocks.
- A few frames are CPU-side: the slowest (11.6 ms) had stage B on-CPU 11.0 ms and the GPU idle ~1.15 ms; three of
  9.6-10.2 ms had 2.9-5.4 ms GPU idle. Tracing overhead may account for part of these **[I]**.
- Each frame is one large command buffer (stage B's, 4.7-10.7 ms), plus small ones from stage A and the present thread.
- **Correction, the same day: "working hard" holds only relative to ordinary frames.** In absolute terms the GPU is far
  from saturated [V]: in the slow stretch (1.00-1.45 s) SMs Active 78% while GR Active ~94% (17 points with the
  graphics engine busy and the SMs empty), SM Issue 45%, DRAM ~8%; warps in flight (Throughput %) pixel 47.1, compute
  3.6, vertex 1.0, unallocated in active SMs 27.2, so achieved occupancy on active SMs ~66% (~52% over all SMs); fast
  stretch (5-8.5 s) ~50%, SM Issue 27%. The user: GPU temperatures run far lower than other games at similar frame
  rates, and the core clocks closer to 3 GHz under real load (here 2.65 GHz, "prefer maximum performance").
  Hypothesis [I]: the slow frames end ~600 render passes (T-F1); if our Vulkan translation drains the GPU at pass
  boundaries / barriers, the SMs sit empty there. Matters most for weaker GPUs, where the slow frames would grow
  non-linearly. Next: Nsight Graphics GPU Trace per pass.

### N-2: Nsight Graphics GPU Trace: the GPU waits for idle most of each frame (2026-10-27, launched by the user; `research-data\ngfx\ngfx-fight-1`)

Setup: `run-game.ps1 -Ngfx` (run.py `GOW3_NGFX`: ngfx GPU Trace Profiler on medievil-runtime.exe, F11 traces 5
frames, Ada "Top-Level Triage", auto-export; `GOW3_SKIP_TOOL_INFO=1`, Reflex on). ngfx traps: `--platform` is
taken by Qt (ngfx does not start); `--args` is split on spaces and keeps only backslash-escaped quotes (run.py
passes `list2cmdline` of the game's arguments); the launched game inherits the environment (`ngfx-test.ps1`). GPU
Trace locks the clocks to base (~2.2 GHz) and forces V-Sync off. The first trace saved; the game ended during the
second (no Windows crash or driver-reset event; its output did not come through ngfx: `GOW3_STDOUT_FILE` added,
`-Ngfx` sets it to `<tag>\game.log`).

Per frame (5 frames, `BASE\GPUTRACE_FRAME.xls`) **[V]**:

| Metric | Range over the 5 frames |
|---|---|
| `fe__cycles_stalled_cmd_wfi_queue_sync` (front end stalled on wait-for-idle) | **44-66% of the frame** |
| `fe__output_ops_cmd_go_idle_queue_sync` (GPU drains) | **312-487** |
| `fe__draw_count` / `gr__dispatch_count` | ~2,190 / ~125 |
| `fe__output_ops_cmd_subchsw_queue_sync` (graphics <-> compute switches) | ~50 |
| `sm__throughput` (= SM instructions vs peak) | 21-34% |
| `dramc__throughput` / `lts__throughput` | 15-23% / 12-19% |
| `gr__cycles_active` | 63-95% |

For half or more of each frame the front end waits for the whole GPU to drain before issuing more work: the
"busy, not working" time, with its cause. Nsight Systems' Vulkan trace (N-1) counts ~102 `vkCmdPipelineBarrier2` a
frame, fewer than the 312-487 drains: other sources (render-pass begin/end, layout transitions, clears / copies,
graphics <-> compute switches, driver-inserted WFIs) **[I]**. Next: per-pass view of the trace in the Nsight
Graphics window (where the WFIs fall), and the barrier / pass sources in the renderer.

### N-3: where the drains come from, by code site (2026-10-27, launched by the user; `GOW3_PERF_DIAG=1`, log `data/t-b1-barrier-sites.log`)

Diagnostic widened: `Runtime::FlushBarriers` now counts every barrier by caller and masks ("(between passes)" when
no render pass was open); before, only barriers that ended an open pass. Survey of the renderer (subagent, read-only):
the shared memory barrier has a fixed destination `ALL_COMMANDS` / `MEMORY_READ|WRITE` (`vk_runtime.cpp:110-112`)
and a source that ORs every tracked access stage, reads included (`:934`); every flush ends the open pass (`:1004`);
sampled / storage textures transition with destination `eAllCommands` (`vk_rasterizer.cpp:2567`, `:2573`, `:2583`,
`:2818`), stored as the image's last stage, so the next transition starts from `ALL_COMMANDS` too.

Last 5 s window before quitting (the fight; 206.8 FPS, 1,034 frames, 1,455 draws/frame), per frame **[V]**:

| What | Per frame |
|---|---|
| Barriers (all) | **174** |
| Render-pass ends | **310**: pass switches 168 (`vk_scheduler.cpp:102`), barrier flushes 124 (`vk_runtime.cpp:1006`), buffer copies 7.5 (`:121`), dispatches 4 (`vk_rasterizer.cpp:1408`), `vk_runtime.cpp:331` 4 |
| Pass switches | other targets 142, same targets for a clear 25 |
| Passes reopened on the same targets right after an end (wasted) | 11 |

Top barrier sites per frame (all at the draw flush `vk_rasterizer.cpp:1074` unless noted):
- Depth ping-pong: `DepthAttachment -> DepthStencilReadOnly` early/late-z -> **all**: 29; back, **all** -> early/late-z:
  25 (+7 with a memory barrier from all-graphics). The depth buffer flips between written and sampled ~30 times a frame.
- Color target -> sampled, color-out -> **all**: 11 + 7 (2 / 3 images) + 2; sampled -> color target, **all** -> color-out: 8.5 (+1).
- Dispatch (`:1405`, between passes) storage image `General > General` **all -> all**: 10; sampled -> storage **all -> all**: 2 + 2.
- Feedback-loop targets (render target also sampled): ~4 + 3 + 3.
- Copies for a depth/stencil upload, transfer-source copies (`vk_runtime.cpp:342`), 1 each.

Almost every barrier has `all` on one side: each is a full GPU drain. With ~300 passes a frame this matches the GPU
trace's 312-487 drains (N-2). Plan: (1) destination = the shader stages that read (vertex/fragment, compute) instead
of `eAllCommands`, so the stored last stage is narrow too; (2) the depth ping-pong: a layout valid for both uses
(no transition) where the depth is only read; (3) the memory barrier's destination per flush; (4) uploads before
the pass (the 11 wasted reopens).

### N-4: change 1, image transitions to the reading shader stages (2026-10-27/28, launched by the user)

`GOW3_NARROW_IMAGE_STAGES` (default on; 0: upstream `eAllCommands`): sampled / storage image transitions in
`BindTextures` / `BindTexturesFromSet` wait for the reading shaders only (`ImageReadStages`: compute, or
pre-rasterization + fragment), stored as the image's last stage. `Image::GetBarriers`: a read by a shader stage not
covered by the stored shader-only stages gets its own read-after-read barrier (chains onto the first), keeping the
earlier readers in the stored stage (`ReadCovered`); stored stages with depth tests / attachments / all skip as
before (T-F2).
- `t-nb1-narrow-on.log`: no visual problems in a fight (the user). Fight windows ~170-220 FPS, p99 5.2-7.9 ms: not
  clearly different from before; the user sees a persistent oscillation on the frame-time graph that was not there
  before (open).
- `ngfx-narrow-1` (with `GOW3_PERF_DIAG=1`; game output in `research-data\ngfx\ngfx-narrow-1\game.log`): fight window
  (187.7 FPS, 939 frames) **163 barriers a frame** (174 before), now narrow: depth ping-pong `fragment <-> early/late-z`
  (~30 + ~29 a frame), color target -> sampled `color-out -> fragment`, storage `compute -> compute` **[V]**; **0
  read-after-read barriers added** (not the oscillation's cause) **[V]**; ~7% still with `all` / `all-graphics`, 14%
  with the memory barrier. The GPU trace saved (`medievil-runtime_2026_10_28_01_58_07.ngfx-gputrace`) but ngfx timed
  out ("Operation timeout") and ending its session closed the game: no auto-export (run.py now passes
  `--no-timeout`). Whether the GPU drains less: from that trace (wait-for-idle share vs N-2's 44-66%).

### N-5: same-spot A/B of change 1, and the PCIe split (2026-10-28, launched by the user; `research-data\ngfx\ngfx-ab-1`)

Build: change 1 live (toggle bit `Gow3Toggle::NarrowImageStages` = 2147483648 in `GOW3_TOGGLE_FILE`: all commands),
"Mapped writes per frame" line (stream buffer / constant ring / staging), shader profiler in `-Ngfx` traces. Two
traces at the same camera and game state, change 1 off (`BASE-2-off-025306`) then on (`BASE-3-on`), 5 frames each,
clocks locked ~2.18 GHz:

| Per frame | Off (all commands) | On (change 1) |
|---|---|---|
| GPU frame | 5.15-6.69 ms, mean 5.71 | 4.90-5.64 ms, mean 5.22 |
| Per draw | 3.30 us (1,731 draws) | 3.12 us (1,672 draws) |
| Go-idle (drains) | 208-214 | 204-211 |
| Graphics <-> compute switches | 47-49 | 47-49 |
| GR active / SM throughput / DRAM % | 72-95 / 24-31 / 23-30 | 86-98 / 28-33 / 28-32 |

Change 1: ~0.5 ms (~9%) a frame, ~5% per draw **[V]** (5 frames a side, suggestive); **the drain count does not move**:
the driver drains at the layout transitions and pass breaks whatever the stage masks **[I]**. Kept on.

PCIe, the port's own writes per frame (fight, ~1,620 draws) **[V]**: constant ring **13.8 MB** (VRAM through the BAR,
~8.5 KB a draw), stream buffer 4.0 MB, staging uploads 2.75 MB, downloads 0.26 MB: ~21 MB. GPU Trace's 60-80 MB
includes its own counter stream (4.3 GB PMA buffer in system memory) and driver command buffers **[I]**.
`CollectRingBindings` (`vk_rasterizer.cpp:490`) copies every small read-only buffer of every stage of every draw,
no reuse.

Order from here (the user, 2026-10-28):
1. Depth ping-pong: ~60 of ~210 drains a frame (depth written <-> sampled, per light **[I]**).
2. Constant-ring reuse: count repeated (address, size, unchanged) bytes first, then reuse copies while the guest
   pages are unwritten and the ring slot is live.
3. Pass breaks that reopen on the same targets (~8-11 a frame).
4. Change 3: the shared memory barrier's destination per flush (tracker redesign).

Further directions (the user): use the game's own sync (PM4 ACQUIRE_MEM / EVENT_WRITE, ignored today) to place
barriers where the game knew a dependency existed, instead of inferring them; be precise about what the CPU and GPU
really share (the PS4's memory is unified, so nothing is declared; the port tracks, re-uploads and copies
conservatively); with that cheaper, revisit culling (whether cheaper proper occlusion culling beats the HZB remap).
Survey of the MGS Peace Walker patches' call caching (DirectX) for Vulkan equivalents: pending (subagent).

MGS Peace Walker comparison (subagent, read-only; `C:\Users\Ty\MGS4-SSAA-AspectRatio-Enabler\MGS4Enabler\pw\src\features\state_cache.cpp`,
docs `MGS4Enabler\docs\pw\frame-pacing.md` 3.3a / 5.1): a D3D11 cache of state-object creation (sampler, blend,
depth-stencil, rasterizer), keyed field by field (not raw bytes: stack padding), ~350 creations a frame -> 0,
game-thread CPU -8%; the cost was waiting for the device lock held across Present, not the calls. Vulkan / port:
samplers already cached (`texture_cache.cpp:1467`), blend / depth / raster states are pipeline state (pipeline
cache) or dynamic state with value-compare setters. Open in the port: per-draw constant-ring copies (item 2 above),
descriptor pushes without comparing to the previous draw (`vk_pipeline_common.cpp:41-76`), `vkCmdBindPipeline`
every draw without a same-handle check (`vk_rasterizer.cpp:1198`, `:1333`), `updateDescriptorSets` (a device call)
on the recording thread (`vk_pipeline_common.cpp:79-84`): time them for lock waits against Submit / Present, the
method PW used.

### N-6: depth writes only with the depth test on (2026-10-28)

The depth target's "written" flag (`ImageViewInfo::is_storage` = DB_DEPTH_CONTROL `depth_write_enable`,
`image_view.cpp:86`) chose the writable layout even with the depth test off, where neither the PS4 nor Vulkan writes
depth (the pipeline already used the effective state, `vk_depth_stencil_state.h:30`). `GOW3_DEPTH_WRITE_EFFECTIVE`
(default on; 0: as before), `vk_rasterizer.cpp` depth target: writable only with `depth_enable` or a pending clear.
Expected: fewer of the ~30 + ~29 depth ping-pong transitions a frame, if those draws have the test off **[I]**.
- Result (`t-dw1-depth-effective.log`, `GOW3_PERF_DIAG=1`): no visual problems; **the ping-pong is unchanged**
  (29.7 + 29.2 a frame): those draws test and write depth for real **[V]**. Kept (correct, free). The barrier keys now
  name the image (`[WxH format]`, `Runtime::Transit`): the ping-pong image is **512x512 D16Unorm** (`t-rr1`), not the
  scene depth (3840x2160 D32S8): a shadow map reused per shadowed light **[I]**, ~38 transitions each way a frame.
  Candidate: rename its backing from a small pool when it is written again after being sampled (drops the
  read -> write half, lets light i+1's shadow overlap light i's pass); after the current items.

### N-7: constant-ring reuse (2026-10-28, launched by the user)

`GOW3_RING_REUSE` (default on; 0: a copy per binding): `CollectRingBindings` reuses a ring copy of the same guest
(address, size) within one guest command buffer (graphics queue only). The table resets (`Rasterizer::CloseRingReuse`)
at each top-level command buffer and at `WRITE_DATA`, `DMA_DATA`, `WAIT_REG_MEM`, `MEM_SEMAPHORE` waits and `REWIND`;
GPU-written ranges are skipped before the copy as before. `ConstantRing::Hold` keeps each reusable region from the
copy on; closed epochs are queued and released once the GPU completed every packet recorded before they closed.
- `t-rr1`: the first version merged closed epochs into one floor whose release point kept moving: never released, the
  ring stayed full (0 MB) and everything fell back to the stream buffer (~10 MB/frame, 142-168 FPS). Fixed (a queue).
- `t-rr2` (~1,160 draws/frame, at the 237 cap): constant ring **1.93 MB copied + 8.13 MB reused** a frame (81%
  reused), stream buffer 2.1 MB: **~4.0 MB a frame through the BAR, was ~17.8** (t-ab-1, ~1,620 draws) **[V]**; p99
  4.57 ms, stddev 0.15-0.19 ms; no visual problems (the user). The one ~8 ms frame per 5 s window was the
  `GOW3_PERF_DIAG` report.

### N-8: panning hitches, the stream-class table, and logging cost (2026-10-28, launched by the user)

- `t-rr3-clean` (no diagnostics): fights hold up (most windows 200-230 FPS, p99 ~5.5-7 ms); panning hitches 13-17 ms
  where new content enters view. The user: 1% / 0.1% lows higher in heavy fights than two days ago.
- `t-pan1` (`GOW3_SLOW_FRAMES=1.6`, `GOW3_SECTIONS=1`): gameplay hitches 13-15.5 ms: stage B **`ObtainBuffer` 10-12
  ms** (1.9 ms in ordinary frames with the same draws and uploads), stage A draining 12 ms. Not the residency pool
  (no chunk then), not the constant ring (it never fell back). The logging was heavy: ~30 unbuffered printf a slow
  frame on the flip path, 862 lines; now formatted and queued to a background writer (`gpu/shim/gow3_async_log.h`),
  the slow-frame lines and the `GOW3_PERF_DIAG` report alike.
- `t-pan2`: `ObtainBuffer` split into sub-sections (`obt_readbacks`, `obt_regions`, `obt_stream`, `obt_resident`,
  `obt_sync`): **`obt_regions` 8-12 ms** in the hitches **[V]**. The region bits are lock-free; the block's
  `stream_class` (small-buffer state by address) was an `unordered_map` cleared at 262,144 entries (ring buffers:
  new addresses every frame), the clear and each rehash on stage B **[I]**. Replaced by a fixed 65,536-entry
  direct-mapped table (`BufferCache::StreamClass`; an evicted address starts again as new).
- `t-pan3`: `ObtainBuffer` ~0.5 ms in every slow frame **[V]**; the user: a big improvement. Remaining stutters with
  33-100 MB of image uploads in one frame: `end of pipe` (`ProcessDownloadImages`) ~7 ms with a ~7 ms GPU tick wait
  on the next frame, and `begin render` 3.6-6.9 ms (uploads / detiling inside `BeginRendering`).
- A/B without diagnostics, same panning, gameplay windows (>900 draws) **[V]**:

  | | Tonight's changes off (`t-ab-tonight-off`) | On (`t-ab-tonight-on`) |
  |---|---|---|
  | FPS (median window) | 197.2 | 207.8 |
  | Worst frame (median / max) | 9.3 / 510 ms | 7.2 / 12.6 ms |
  | Windows with a frame > 12 ms | 4 of 11 | 1 of 16 |
  | p99 (median window) | 6.65 ms | 6.15 ms |

  Tonight's changes are a net gain; the large stutters in the logged runs were mostly the logging. **Judge
  smoothness only from runs without `GOW3_SLOW_FRAMES` / `GOW3_SECTIONS` / `GOW3_PERF_DIAG`.**
- HZB occlusion during panning: virtually all results 3 frames old, as two days ago (`t-rp1`); the 1-2-frame-old
  results appeared only on the level-select map.
- Level-select map oscillation (`t-pan1`, 03:51:26-46): bimodal frames (~4.7 ms and ~8.5-10 ms) at ~620 draws,
  stage B ~70% idle, stage A not waiting for submissions, no port-side wait growing. The user: the same screen is
  normally flat when moving between selections, so not the GPU load or the limiter alone: something intermittent.
  Open.
- Next (the user): image upload budgeting regardless (streaming costs much more in this port: detection, staging,
  detiling, upload, all on the pacing threads): first count what a burst is (re-uploads of images with a GPU copy:
  deferrable; first uploads: not), then a per-frame budget for deferrable ones, and uploads out of `BeginRendering`.
  The end-of-pipe readback wait after a burst.

### N-9: UE4 streaming / traversal settings for this game (2026-10-28, research subagent; to test)

Engine: **UE 4.21** (`++UE4+Release-4.21` in the binary, `plan-baseline-issues.md:41`). Every cvar below is in the
binary (UTF-16 strings in `out/boot-linked.bin`, checked 2026-10-28), so none is silently ignored. Defaults marked
(guess) are the subagent's memory of 4.21, not verified.

| Cvar | Effect | Default | Try | Cost |
|---|---|---|---|---|
| `r.Streaming.MaxEffectiveScreenSize` | caps the screen height used to pick wanted mips | 0 = actual (guess) | 1080 | softer close-ups at 4K; at 4K every texture wants ~1 mip more than on PS4 (~4x bytes) |
| `r.Streaming.HiddenPrimitiveScale` | wanted resolution for textures not recently seen | 0.5 (guess) | 1.0 | memory only; stops pan-away / pan-back stream-out and back in |
| `r.Streaming.MaxTempMemoryAllowed` | temp memory for in-flight mip updates: caps a batch | game 35 | 16-24 | slower sharpening |
| `r.Streaming.MinMipForSplitRequest` | load visible mips first, then hidden ones | 0 | 10 | none |
| `r.Streaming.NumStaticComponentsProcessedPerFrame` | components added per frame while a level becomes visible | 50 | 10-25 | levels appear a bit later |
| `s.AsyncLoadingTimeLimit` / `s.AsyncLoadingUseFullTimeLimit` / `s.PriorityAsyncLoadingExtraTime` | game-thread async loading budget | 5 / 1 / 15 (guess) | 2 / 0 / 5 | pop-in later |
| `s.LevelStreamingActorsUpdateTimeLimit`, `s.LevelStreamingComponents(Un)RegistrationGranularity`, `s.UnregisterComponentsTimeLimit` | time-slice actor / component (un)registration | 5 / 10 / 5 / 1 (guess) | 2 / 5 / 2 / 0.5 | levels finish later |
| `s.ForceGCAfterLevelStreamedOut` | GC right after a level streams out | 1 (guess) | 0 | memory freed later |
| `r.Shadow.MaxNum{Point,Spot}ShadowCacheUpdatesPerFrame` | caps shadow-cache refreshes a frame | -1 (guess) | 2-4 | briefly stale shadows |

Avoid: `r.Streaming.FullyLoadUsedTextures=1`, `r.Streaming.PoolSize=0` / `r.TextureStreaming=0` (the pool must fit
the Garlic heap), debug cvars. Already tested: S1 (`AmortizeCPUToGPUCopy`, 4 textures a frame) little effect; S2
(pool 1600) fixed small pans, not large ones. The "Epic" quality preset raises view / LOD distances (more draws and
wanted textures at 4K).

Stream-in in 4.21 allocates a new texture with more mips, copies the shared mips GPU-side (`RHICopySharedMips`),
uploads the new ones and swaps; the old texture renders until then. Port idea: such a new image whose low mips come
by GPU copy could keep the old image bound for a few frames while its upload is spread (correctness care needed).
Before any of this: `GOW3_TEXCACHE_STATS=1` names the images in the 33-100 MB bursts: C3 found a 64 + 32 MiB 4K
render-target pair per torch (UE4's render-target pool, undefined memory uploaded); if the bursts are such targets
first used other than as targets, extending C3 removes them outright.

### N-10: what the image upload bursts are (2026-10-28, launched by the user; `t-up1-refresh-sites.log`, `GOW3_TEXCACHE_STATS=1`)

Run 21:20:47-21:27:01; level started 21:23:19. **Not mainly texture streaming [V]:**
- Menu: the intro movie (`gameintro.mp4`, 21:21:11-21:23:19) re-uploads its YUV planes (1920x1088 R8, 960x544 R8G8,
  1984x1088 R8) ~30 times a second, 9.1 GB in all; suspended at the level change (T-M1) as designed.
- Gameplay (~3.5 min), the large single uploads: **4K render-target-pool images first used as a non-target**
  (3840x2160 RGBA16F x4 at 64 MB, RGBA8 x4 at 32 MB, + an RT pair): ~446 MB, one at a time at 23:23, 23:43, 24:33,
  26:03, 26:28, 26:58: the 33-100 MB frames; **128x128 RGBA16F 512-layer arrays** 86 MB each (23:23, 24:38);
  4096x4096 BC3 full chains 21 MB each (mostly at the level start).
- Real texture streaming (BC1 / BC5 1024-2048, full chains): ~150 MB, spread evenly (~5-15 MB per 5 s).
C3 skips the undefined upload only when the first use is as a render / depth target. Extending it to other first
uses is safe only if nothing real was written there (streamed textures also land in recycled memory). The refresh
list now adds ", undefined (unmap-freed)" and the first use's caller (`RefreshImage` / `UpdateImage` take a
`std::source_location`), to decide.

### N-11: render targets uploaded before being rendered into; the map oscillation's writer (2026-10-28, launched by the user)

- `t-up2`: the refresh list names the first use: the 4K uploads (3840x2160 RGBA16F at 64 MB, RGBA8 at 32 MB) come
  from `vk_rasterizer.cpp` color-target binding (`UpdateImage` before rendering into it), not flagged undefined.
- `GOW3_CLEAR_SKIPS_UPLOAD` (skip when the pass fast-clears the whole image): **0 hits** (`t-up3b`): those passes do
  not clear. Kept (harmless), no effect.
- `GOW3_UNDEFINED_GPU_FREED` (`FreeImage` remembers freed GPU-written images' addresses; a new image there is
  Undefined): 0 hits in the menu (`t-up4`): the 4K targets were in fresh memory, no image had been there.
- **`GOW3_NEW_IMAGES_UNDEFINED`** (default on; 0: off): every new image is Undefined until its first use; a first use
  as a render / depth target skips the upload (C3's path), any other first use uploads as before (textures the CPU
  loads unchanged). `t-up5`: **no 4K render-target uploads in the refresh list**; gameplay image upload peaks 6.5-8.1
  MB/s (12.5-14.1 in `t-up3b`); no visual problems (the user). (The "not uploaded first" counter now counts every
  render-target first use of an Undefined image, dirty or not: it overstates the saving.)
- **Map oscillation (`t-up4`, `t-up5`) [V]:** write-fault downloads only during the event: 14 -> 28 -> 31 -> 30/s,
  127-195 ms of GPU waits a second (0 otherwise); `GOW3_PERF_DIAG`: **`guest+0x20da4d0` writing page 0x2010450000**,
  23-27/s. Ghidra (`DisasmAround.java 20da4d0`): a loop that reads a u16 index, loads a 4x4 matrix (64 bytes) and
  stores it transposed as 3x4 (48 bytes) into a buffer returned by a virtual call (`[rax+0x468]`): UE4 GPU-skinning
  bone matrices **[I]**. The page counts as GPU-written, so each write downloads it first (~7 ms). Open: why the page
  is GPU-written (a shader writing there, a pool reused, or a writable binding that is never written).
  Also seen (no waits): `guest+0x68e109` / `0x68e149` / `0x1538f35` / `0xba9a49` on page 0x204aae0000.
- `run-game.ps1`: rolling logs (an existing `<tag>.log` moves to `<tag>.<end time>.log`; a re-run of the same command
  overwrote `t-up3-clear-skip`).

### N-12: why the map's bone page counts as GPU-written (2026-10-28, launched by the user; `t-map1-gpu-writer.log`, `GOW3_PERF_DIAG=1`)

New in the write-fault report: who last made each 64 KiB page GPU-written (`ObtainBuffer` caller, the shader for
shader bindings via `BufferCache::NoteGpuWriterShader`, the range, the count). The oscillation did not happen this run
(the user), but the faults did **[V]**: page 0x2015060000, written by `guest+0x20da4d0` (bone matrices), `0x1158f78`,
`0x1538f35`, up to ~60/s; **GPU-written by shader `0x86c25cc15153c173` (writable buffer binding,
`vk_rasterizer.cpp:2310`), range 0x2015060c00 +0x14** (20 bytes = 5 dwords: an indexed indirect-draw argument block
**[I]**), ~800-1,000 marks a second. This run the downloads were served without waiting (readback queue: 1.3 ms of
GPU waits a second; 127-195 ms in `t-up4` / `t-up5`): **the oscillation is the same faults landing while that
shader's GPU work is still in flight** **[I]**, which is why it comes and goes.
Cause: the game's allocator puts a 20-byte GPU-written block in the same page as a CPU-filled bone buffer; the port
protects per page, so every bone write faults and downloads bytes the CPU never touches. Options: (1) on a write fault,
download only when the address is near a GPU-written range, re-protecting later (care: later CPU writes into the
range); (2) keep those small ranges' twin / readback copy always ready, so a fault never waits (extends what already
served this run); (3) drop the mark when the shader's write did not happen (unlikely here). Start with (2).

### N-13: the map oscillation's waits (2026-10-28, launched by the user / by Claude at the user's request)

The write-fault paths (`BufferCache::ReadMemory`): a twin (no wait) when the faulting 4 KiB page holds <= 1 KiB of
GPU-written bytes still in flight; else a download widened to a 512 KiB window, which waits for the newest GPU write
anywhere in it. `t-up5` (oscillating): all 23-27 faults/s on the readback queue, twins 0, 127-158 ms of waits a
second; `t-map1` (flat): twins 30-52/s, 1-3 ms.
- `GOW3_FAULT_PAGE_DOWNLOAD` (default on): a page whose GPU bytes are finished downloads alone (no wait). `t-map2`:
  the oscillation came back with **0** such downloads: not the case.
- Then: a page with no GPU-written bytes needs no download (CPU-modified, its GPU mark cleared); the twin limit
  `GOW3_GPU_WRITE_TWINS_MAX` 1 KiB -> **16 KiB**; the cases left to the window counted (unknown tick, too big for a
  twin). `t-map3-fault-cases`: no oscillation; the map's ~35 faults/s **twinned** (33.8/s), the rest finished-page
  downloads; **0** faults in any of the other cases; 0.1-0.6 ms of waits a second **[V]**. So the oscillating runs'
  page most likely held more than 1 KiB of GPU bytes still in flight **[I]** (intermittent: one flat run does not
  prove it; the counters name the case if it returns).

### N-14: bumps with stats off: the constant ring ran full (2026-10-28, launched by the user)

The user: with `-NoStats` (no `GOW3_FRAME_STATS`) the light area's flat graph became fast bumps 210 <-> 160 FPS,
0.1% low ~145 (~200 before); with stats on it was flat (`t-pan4`). Not the logging: nothing changed since last night
runs only with stats off (the background writer starts only with slow-frame / `GOW3_PERF_DIAG` lines; the new
counters are unconditional, the same in both modes). Bisect with `-NoStats` (the user's eyes, no logs):
- `t-nostats3`: all eight switchable changes of the last two nights off: **flat**.
- `t-nostats4`: tonight's five off (images undefined, GPU-freed, cleared-target, fault-page, twins 1 KiB): **bumps**.
- `t-nostats5`: also `GOW3_RING_REUSE=0`: **flat**. **Ring reuse.**
Cause [V]: ring reuse holds every copy of a guest command buffer until the GPU completed it (N-7); with stats off
stage A runs further ahead and the **32 MiB** ring ran full: allocations retried retirement (a semaphore query each)
and fell back to stage B's stream path. The stats work slowed stage A just enough to stay under. New: the ring logs
"Constant ring (5 s): N allocations found it full ..." only when that happens (background writer, no stats switch).
**Fix: `ConstantRing::Capacity` 32 -> 96 MiB** (VRAM through the BAR). `t-nostats6-ring96`: one full allocation in
the run (loading); the user: light-area **0.1% low 230+**, average and 0.1% often converge when left to settle, an
occasional small bump (open).

### N-15: heavy-area 9-10 ms frames with the GPU partly idle: ring reuse (2026-10-28/29, launched by the user)

The user, heavy area while panning: 220 -> 100 FPS jumps with little change on screen, GPU usage down into the 80s
in those frames; "a regression". Bisect (heavy area):
- `t-gpu1-tonight-off` (tonight's five switches off): spikes. `t-gpu2-ring32` (ring 32 MiB): spikes.
- `t-flip1-split` (new sections `flip_signals` / `flip_present` in `SignalFlip`): 70 spike frames, ~1,500-1,800
  draws, stage B 4.4 ms median in `flip_present` (0.18 ms in samples): stage B waits in the guest's present for the
  GPU, which is itself slow and partly idle in those frames. Where it shows, not the cause.
- `t-nostats5-ring-off` (`GOW3_RING_REUSE=0`, run earlier in the night for N-14, re-checked by the user in the heavy
  area): **the spikes are gone.** **Ring reuse.**
The ring was not full in the spiky runs (one "found it full" report each, at loading), so it is not N-14's fallback.
Mechanism not known [?]. **Fix: ring reuse off by default** (`GOW3_RING_REUSE=1` turns it on for tests); its gain was
CPU-side (BAR writes ~17.8 -> ~4 MB a frame, N-7), small next to these frames. Open: a same-spot A/B with stats and
slow-frame lines to find what the GPU waits on with reuse on. Frames queued 2 (the user, live in the menu, with
reuse on): did not help; back to 1.
- `t-reg2-reuse-default-off` (the new default, stats off; log has no frame data): the user, panning the heavy area
  that spiked: **clean, 0.1% low ~160** (with the spikes 70-100; ~125+ before these two nights).

### N-16: research: where heavy frames lose time; constant-ring stamp fix (2026-10-29)

Offline study, details in [study-frame-cost-2026-10-29.md](../study-frame-cost-2026-10-29.md). Main points:
- **Corrections.** N-4/N-5's "~9% GPU gain" from narrow image stages is GPU *idle* variance; GPU active time
  4.876 -> 4.836 ms (-0.8%) in ngfx-ab-1 [V]. The ngfx fight-1 "10 ms" frame is 6.3 ms of work + 3.7 ms idle.
- **Two kinds of 10 ms frames:** idle-dominated (the GPU waits for stage B: lockstep with frames_queued=1, both
  sides ~4.1-4.6 ms in heavy views) and real 9.5-10 ms GPU work in **bursts of 30-80 frames in fights** (nsys, t-ab,
  ngfx-narrow-2: ~2x shader instructions per pixel, not depth-only work). Busy GPU clocks dip to 2.06-2.35 GHz in
  ~12% of samples (nsys GPU metrics).
- **Largest single lever found:** UE4 preshadows: the preshadow cache is full and 23-45 preshadows per frame are
  re-rendered (260-445 draws, 94-160 passes in the RenderDoc captures). First test: `r.Shadow.Preshadows=0` (bound).
- CPU: bulk descriptor copy (Bloodborne), sampler handles in the texture-set memo, memoizable sets containing the
  current target (`key = 0` at vk_rasterizer.cpp:2679/2692), LTO (off in build.sh, CMake default on).
- **Ring bug [V]:** `ConstantRing::Stamp` published a pending stamp only when a different end arrived; once the ring
  was full the position stopped, the last stamp was never published and the ring stayed full for good:
  `t-gpu1-tonight-off` from line 418 on, ~1.7 M failed allocations a second (each a retirement scan with a semaphore
  query on stage A), all constants on the stream buffer (reuse on). Fixed: the same end on a later tick publishes.
  Not shown to be the N-15 cause (t-pan5 / t-flip1 were not stuck); reuse stays off.

### N-17: baseline on current defaults (2026-10-29, launched by the user; `t-base1.log`, `research-data\smi-base1.csv`)

Reuse off, stamp fix, bind counters; stats + `GOW3_SLOW_FRAMES=1.6` + `GOW3_SECTIONS=1`; nvidia-smi at 100 ms.
**Measurement artifact:** the descriptor-push counter hashed each push byte by byte on stage B: "descriptors"
0.68 us/draw (t-pan5 0.27): ~+0.4 us a draw in this run. Result kept (0 identical pushes), hash removed.
- Capped stretch (20:38:45-20:40:25, ~1,160 draws): flat at 237, p99 4.45-4.57 ms; GPU 384 W, 92-93%, 2,790 MHz.
- Heavy, ordinary frames (samples from 20:40:45): 4.80 ms, 1,308 draws, stage B packet 4.26 ms (draw 3.29, tasks
  0.80; ~3.85 ms without the artifact), busy 92%, ticks 0.14 ms: **stage-B-bound**; GPU 330-390 W, 84-96% then.
- Heavy slow frames: 101 of 133 wait for the GPU (7.0 ms, ~1,140 draws, ticks 2.05, flip_present 2.12 ms), in bursts
  (20:40:36-41: 62 in a row at 7-7.5 ms with ~710-740 draws; 20:41:3x: 83) coinciding with 415-440 W and SW power cap
  (clock only 2,715-2,745): **real GPU work with few draws** (pixel/effect cost). 32 CPU-slow (8.0 ms, 1,406 draws).
- Pipeline binds equal to the previous draw's: 68-72% of draws; descriptor set updates (device call) 33-103 a frame
  at 0.3-0.6 us each: negligible.

### N-18: preshadows off (2026-10-29, launched by Claude with the user's go; `t-pre1-preshadows-off.log`, `research-data\smi-pre1.csv`)

`GOW3_UE4_CVARS='r.Shadow.Preshadows=0'`; build without the N-17 hash. Route not identical to t-base1, so sampled
frames are compared at matched draw counts:

| draws | passes base1 -> pre1 | frame ms | stage B packet minus descriptors ms |
|---|---|---|---|
| 1100-1300 | 177 -> 145 | 4.22 -> 4.29 | 2.41 -> 2.83 |
| 1300-1500 | 297 -> 165 | 4.89 -> 4.54 | 3.50 -> 3.32 |
| 1500-1800 | 315 -> 154 | 5.05 -> 4.96 | 3.52 -> 3.70 |

- The cvar works: passes per draw roughly halve in heavy views [V]. At a matched draw count stage B and frame time
  are about equal once N-17's hash is taken out: the saving can only come from fewer draws in the same view, which
  a different route cannot show. A fixed-spot A/B is needed.
- **The GPU-bound bursts are not preshadows [V]:** still there (20:53:14-19: 58 frames at 9.2 ms; 20:56:24-29: 49
  at 8.2 ms), 405-444 W and power-capped as in t-base1. Next for them: what is on screen, then a GPU trace in one.
- Screenshots (NVIDIA overlay, 20:55:13 / 20:55:26, Dan by the mausoleum and a tree): no visible artefact; no
  preshadows-on image of the same spot to compare yet.

### N-19: what the fight's slow frames are, per pass (2026-10-29, launched by Claude with the user's go; `t-prof1-fight-bursts.log`)

`GOW3_GPU_PROFILE` now also splits each 5 s window's scene parts (profiled frames >= 1 ms) into slow (>= 1.35x the
median of the last 128) and other, and prints the labels by growth. Same fight as the ngfx captures. Two kinds [V]:
- **CPU-late** (21:12:09, 21:12:49): the growth is "(between submissions: GPU idle)" +1.8 ms: stage B late.
- **GPU effect frames** (21:12:24-29: 28 slow frames, 7.95 ms vs 4.94 with the **same** draws and passes, 1,287 /
  261 vs 1,246 / 262; ticks 2.4 ms): the growth is in 4K `R16G16B16A16Sfloat` passes with scene depth
  `D32SfloatS8Uint`: vs 6f178d79bf2802f1 / ps b3592cf66d1638b3 +2.33 ms (5.1 passes vs 1.2); at 21:12:54
  vs 86dfe619e1b27d2e / ps f1d9870c6f9f1c3c +1.28, 4679638716af6d38 / 62aaa0ddeadc0a24 +0.75, cde82342612428f3 /
  5a186d1550c17597 +0.46, 08072e6863c66fd1 / d3a2b7fa159fd140 +0.40. Translucent effects covering much of the 4K
  screen: pixel cost, not draws. (study-heavy-frame-map phase 10 says translucency draws into SceneColor; the N-16
  critic says its own target. If it is UE4's separate translucency, `r.SeparateTranslucencyScreenPercentage` applies;
  the N-16 drop of that cvar rested on narrow-2 counters and is reopened by this.)

### N-20: the fight's effects at half resolution (2026-10-29, launched by Claude with the user's go; `t-prof2-translucency-50.log`)

`GOW3_UE4_CVARS='r.SeparateTranslucencyScreenPercentage=50'`, `GOW3_GPU_PROFILE=1`. **The N-19 effect passes are UE4
separate translucency [V]:** all of them now run at 1920x1080 (`R16G16B16A16Sfloat`, depth `D32SfloatS8Uint`), e.g.
vs 6f178d79bf2802f1 / ps b3592cf66d1638b3, vs 86dfe619e1b27d2e / ps f1d9870c6f9f1c3c, vs 4679638716af6d38 /
ps 62aaa0ddeadc0a24. Slow scene parts: effect-pass growth <= 0.09 ms in every window (t-prof1: +2.36 and +2.91 ms
in its effect windows), with effects on screen about as much (window means of those passes up to 0.13 ms vs 0.17).
The remaining slow frames are all "GPU idle" growth (+3-4 ms): stage B late. This fight was much heavier than
t-prof1's (1,691 draws / 424 passes in slow frames vs 883 / 191), so overall FPS is not comparable between the runs.
Visual cost (UE4's upsample of half-resolution translucency at 4K): to judge by the user.
- **Setting (built, not run yet):** `effects_resolution` = 100 / 75 / 50 in medievil.ini, the in-game menu (Graphics,
  next to Graphics quality; on restart) and the launcher (Resolution and quality); `ue4_override.apply` writes
  `r.SeparateTranslucencyScreenPercentage` for 75 / 50. Default 100 (PS4 look) until the user has judged 50 / 75.
- The user: the slow fight is 4-5 enemy **death effects** at once; most other separate-translucency effects are
  rarer. Wanted: those effects cheaper at full quality, or only those at lower resolution. The heavy area behind the
  fight is mostly occluded yet drawn (1,691 draws in t-prof2's fight vs 883 in t-prof1's): HZB occlusion is lenient.

### N-21: why the death effects cost 2-3 ms (2026-10-29, launched by Claude with the user's go; `t-diag1-death-effects.log`, shader dumps in `user\shader\dumps`)

`GOW3_GPU_PROFILE=1 GOW3_PERF_DIAG=1 GOW3_DUMP_SHADERS=1` (diagnostics only: shader dumping and the reports made
stage B 10-20 ms late in slow frames; not a smoothness run). Death-effect windows again: ps b3592cf66d1638b3
+1.16 ms in slow scene parts at 4.2 passes a frame vs 1.3.
- **The shaders are light [V]:** ps b3592cf66d1638b3 is 1,372 bytes of GCN, 593 IR lines, 6 texture samples
  (2 explicit-LOD: scene depth for soft particles), no loops, no discard, ~90 interpolated inputs; f1d9870c6f9f1c3c
  4 samples; 62aaa0ddeadc0a24 5 samples + 1 image read. Nothing the translation makes expensive.
- **So the cost is overdraw [?, consistent]:** large soft particles of several deaths at once, blended into an
  `R16G16B16A16Sfloat` 4K target many layers deep (8 bytes read + write per layer and pixel). Fewer pixels is the
  fix (N-20: half resolution removed the growth). The extra pass splits during deaths (~3 a frame) cost a barrier
  each, under ~1 us of drain by N-16's measurements: not the 2 ms.
- Only the death effects at lower resolution is not available through UE4 (separate translucency is per material,
  one target for all); a port-side half-resolution target for chosen pipelines would be a large change. The
  `effects_resolution` setting (75 / 50) is the practical lever.
- Occlusion (the user): the effects draw after UE4 builds its HZB from opaque depth and write no depth, so they cannot
  disturb occlusion. The lenient HZB culling behind the fight is its own item (next).

### N-22: the HZB's small mips were never rendered (2026-10-30, launched by Claude with the user's go; `t-hzb1-mip-targets.log`, `t-hzb2-micro-mips.log`)

The user: HZB culling is "very gentle" behind the alley fight (detailed area hidden by the crypts still drawn). HZB
culled ~17% of draws where hardware queries culled 63-68% (T-O2c), and the remap loses under 1% of keys (fight
windows of t-prof1: ~400-500 keys a frame, 0.2-1.5% read visible unmatched): the leniency is in the results.
- **Cause [V]:** UE4 4.21 builds its HZB (2048x2048 `R16Sfloat`, 11 mips at 4K, 2D thin tile mode 14) one mip per
  render pass, reading the mip above. shadPS4 lays out mips smaller than a macro tile micro tiled
  (`ImageSizeMacroTiled` downgrade), and the guest's colour buffer for such a mip has the 1D tile mode (13, array
  mode 2); `ImageInfo::MipOf` rejected any array mode difference. t-hzb1 (`GOW3_TEXCACHE_STATS=1`, new "Mip target"
  lines): mips 1-4 views of the HZB; mips 5-10 (64x64 down) never resolved: each was an image of its own (created on
  the first frame before the HZB grew to that mip, never merged), so the HZB's own mips 5-10 held nothing rendered and
  every box tested at those levels (large on screen: buildings behind the crypts) read visible.
- **Fix:** `MipOf` accepts a 1D thin target for a mip the macro tiled parent's own layout made micro tiled (only that
  case). `GOW3_MICRO_MIP_TARGETS=0`: off. The HZB remap line counts results read hidden.
- **t-hzb2 [V]:** mips 5-10 all "view of the mip". Hidden 30-67% of tested keys in gameplay (menus ~9%). Same
  alley / fight route as t-hzb1: ~850-1,460 draws a frame vs ~1,150-2,120, gameplay windows 186-237 FPS vs 162-215,
  p99 4.4-7.1 ms (one 9.0) vs 5.6-10.0 ms. The user's overlay at the end: 217.7 avg, 1% low 184.5, 0.1% low 164.9
  (t-hzb1: 207.6 / 170.6 / 94.3, load spike included). Screenshots of both runs: no missing geometry.
- **t-hzb3-clean** (`-NoStats`; overlay only): the user: "the 1% and .1% lows are higher in the fight, and
  significantly higher almost everywhere else". At the gargoyle (Graveyard), 1.7 min overlay window: 227 avg, 1% low
  179-235, 0.1% low 158-208. A camera angle with the horizon in view gave a large spike when it came into view, then
  a steady small oscillation; looking down: flat at the cap.
- **t-hzb4-oscillation** (stats, `GOW3_SLOW_FRAMES=1.4`; HZB line now has hidden min-max per map and per-key flips),
  camera held still on each view [V]: looking down ~920 draws, 235-237 FPS, p99 4.3-4.8 ms, 130-138 hidden a map,
  ~0.1 flips a frame; horizon in view ~1,430 draws, ~228 FPS, median 4.24, p99 5.4 ms, 168-176 hidden a map,
  ~0.3 flips a frame (of ~650 tested). **Visibility is steady: the oscillation is not occlusion.** That view's
  ~1,430 draws at ~3 us in stage B is ~4.3 ms against the limiter's 4.22: frames just over the cap. Before the fix
  every heavy view was well over it (the old 130-160 lows). The lever there is stage B per draw (S1 and the rest).
  The spike when the view opens up: the background now culled arrives in one frame with 2-3 frame old results.
- Not checked yet: other levels.

### N-23: the view-switch spikes after the HZB fix (2026-10-30, launched by Claude with the user's go; `t-hzb5-switch-waits.log`, `t-hzb6-long-waits.log`, `t-hzb7-switch-profile.log`)

With real culling, switching the gargoyle view (Graveyard) between looking down (~920 draws, flat at the cap) and the
horizon (~1,430 draws) gave 8-9.5 ms frames in t-hzb4 (and the clean t-hzb3): stage A draining ~5 ms while stage B
waited ~5 ms on GPU ticks, 100-180 image lookup misses (normal: under 15).
- **Trigger [V]:** with the horizon in view the game frees and re-creates `512x512 D16Unorm` depth targets 12-38 times
  a second through guest unmaps (`GOW3_TEXCACHE_STATS`: "freed by guest unmaps" / "created again"), now and then the
  4K RGBA16F + RGBA8 pair: the torch case of C3 (T-R1 / T-C3b, worst frames 7-11 ms left after C3). Looking down:
  none. Not new: t-hzb1 (before the HZB fix) had ~1,200 such creates in its run.
- **The wait [V]:** `GOW3_LONG_WAITS=1` (new: GPU waits >= 1 ms by site and thread): in gameplay only
  `vk_presenter.cpp:560` on `gow3:DrawRec`, the frames-queued bound (texture_cache.cpp:234 only at loads). t-hzb6 is
  not a pacing run: the display ran at fixed 240 Hz (median 4.17 ms, worst 8.4 ms in every window, overlay max 239.7;
  G-SYNC not engaged that launch).
- **The slow GPU frames [V]:** `GOW3_GPU_PROFILE` (t-hzb7): 1-2 a window, growth almost all "between submissions: GPU
  idle" (+3.1 to +4.7 ms), the base pass +0.4-0.8 ms; the 512x512 D16 passes unchanged. **The GPU is starved, not
  loaded** (the user saw the GPU usage drop).
- **Diagnostics hide them [V]:** no 8-9 ms frames with `GOW3_PERF_DIAG` + `GOW3_TEXCACHE_STATS` (t-hzb5) or
  `GOW3_GPU_PROFILE` (t-hzb7); both only measure (checked), so it is timing. The user (t-hzb7): "panning in the heavy
  area has the best frame time graph that it's had", no large spikes, smaller ones on view changes; a persistent
  oscillation ~225-160 FPS with the horizon in view (N-22: stage B at the cap). Overlay 1% low 166-186, 0.1% 142-164
  (with the profiler on).
- Next for the spikes: keep images a guest unmap frees for reuse when the same target comes back at the same address
  (no re-creation, no lookup-cache invalidation), measured with clean runs and the overlay.

### N-24: targets a guest unmap frees are parked for reuse (2026-10-30, launched by Claude with the user's go; `t-park1-check.log`, `t-park2-clean.log`)

N-23's spikes come with UE4's render-target pool decommitting the torch shadow maps (512x512 D16) and the 4K pair while
unused: each unmap freed the images (C3 only stopped their re-upload), the next use made them again.
- **Change:** `TextureCache::UnmapMemory` parks a render / depth target (not aliased, not a scene proxy, <= 128 MiB)
  instead of freeing it: unregistered, untracked, metas and pending downloads dropped as in `DeleteImage`, the Vulkan
  image and its views kept. A new image with the same address and geometry takes it back (dirty, no usage, Undefined
  as C3). Evicted after 10 s or over 768 MiB, oldest first. `GOW3_PARK_UNMAPPED=0`: off. The texture cache stats line
  counts parked / taken back / evicted and the time spent making new images.
- **t-park1 (stats) [V]:** 95-100% of parked targets taken back (e.g. 99/99, 248/240), up to ~200 MiB parked, few
  evicted. Making the remaining new images cost 0-4.4 ms per 5 s, max 0.87 ms (4K pairs included): creation itself was
  cheap, so the gain is elsewhere in the free / re-create cycle [?]. Some 4K pairs were still made new while one sat
  parked (likely a texture lookup first, whose geometry fields differ) [I]. The user: torches, shadows, fire, glow and
  haze normal.
- **t-park2 (clean) [V, the user]:** "the big spikes there are gone, it looked about the same as the logging run. The
  .1% lows in the heavy area are the best they've been compared to all previous clean runs."

### N-25: preshadows as a live switch (2026-10-30, launched by Claude with the user's go; `t-park3-clean-preshadows-off.log`, `t-pre2-live-switch.log`)

- **t-park3 (clean, `r.Shadow.Preshadows=0`, parking on) [V, overlay]:** the Graveyard horizon view at the gargoyle,
  the one that oscillated in every earlier run, held the cap: 1.7 min window avg 219.5-221.5, 1% low 233-235, 0.1%
  low 202-219 (t-hzb3-clean: 1% 168-235, 0.1% 106-208); the frame time graph nearly flat.
- **Live switch:** in-game menu > Game > "Applied now" > Preshadows (`preshadows=0/1` in medievil.ini, default 1).
  `runtime_ue4_request_cvar` (src/runtime_extra.c) queues the value; the game's input thread sets the console variable
  through its own `Set` (vtable +0x68), as r.SetRes for native output. `r.Shadow.Preshadows`: TAutoConsoleVariable at
  0x5bcff28 (IConsoleVariable* at +8), registered at 0x1611700 (`lea rsi, [rip+name]`), found as r.SetRes's 0x5c28320
  (`scratchpad cvar_find.py`); the runtime checks those 7 bytes and the image size first. An ini value of 0 is set
  once the game reaches its menu.
- **t-pre2 [V]:** 34 live switches, all applied. Standing still and switching every 5-10 s: ~1,110-1,150 draws a
  frame on, ~960-1,010 off: preshadows ~130-150 draws (~12%, ~0.4 ms of stage B) there; N-16's heavy views re-render
  23-45 preshadows (260-445 draws). **The user:** "The difference is small, and I only noticed it in one place, the
  shadows cast on dan's shoes by himself."
- **Found on the way [V]: the in-game menu stutters the game.** Every stretch with the menu open: ~177 FPS, median
  4.22 ms, almost exactly 60 frames a second at ~8.7 ms (296 per 5 s); closed, the same views 211-237 FPS. Something
  the menu does at 60 Hz costs a frame each time. To find.
- **Frames queued 2 (the user, 2026-10-30):** with the HZB fix, parking and preshadows off, `frames_queued=2` now
  gives "even cleaner frametime graphs"; in all earlier testing it made the big spikes larger (a long stall backed up
  two frames; N-15). Costs one more frame of latency (~4.2 ms at 237). The user's choice in the menu; default stays 1.

### N-26: effects resolution as a live switch (2026-10-30, launched by Claude with the user's go; `t-fx1-live-effects.log`, `GOW3_GPU_PROFILE=1`)

`r.SeparateTranslucencyScreenPercentage` added to the live table: TAutoConsoleVariable<float> at 0x5bd2d68, registered at
0x16651ee (0x145d993 is a lookup that keeps its data pointer at 0x5bc0050, read every frame). The menu row moved to
"Applied now"; no longer a restart change; the override pak still sets it at boot.
- **[V]** Switched to 50 at 04:06:13; from the next profile window (04:06:20) the separate translucency passes run at
  1920x1080 R16G16B16A16Sfloat with D32S8 depth (before: 3840x2160): UE4 re-sizes the target live.
- **The user:** "Slightly less sharp at 50%, but it's hard to notice on most things, because they're in motion. I
  imagine 75% would be very difficult to tell, and even at 50%, you'd be hard pressed to notice it while playing on
  anything but a setup like mine (32" 4k OLED, which I stand fairly close to)."

### N-27: single-frame stalls and the fight dips, measured per frame (2026-10-30, merge branch `merge-1.3.8`, launched by Claude with the user's go; `t-m138-flip-1`, `t-m138-flip-2-host-off`, `t-lab-flip-1`, `t-m138-stall-1` + WPR `stall-1.etl`)

The per-second stats average the tail away. Runs without stats (`-NoStats`) with the flip trace instead
(`GOW3_FLIP_TRACE=research-data\flip\<tag>.csv`: one line per pipeline stage per frame, cheap). Tools:
`research/tools/flip_lows.py` (1% / 0.1% lows per 5 s), `flip_stages.py` (stages of single frames),
`flip_stalls.py` (isolated stalls per minute at the cap), `etw_timeline.py` (threads on-CPU around a moment of a WPR
export). The trace now starts with a `start` row (steady_clock origin = QueryPerformanceCounter), so a frame's time
converts to wall time and to a WPR capture's offset (the export header's `Trace Start` is a FILETIME).
- **Fight dips [V]: GPU-bound, and the same before the merge.** The ~100 FPS the user sees: 86 frames over 0.74 s,
  ramping 7.6 -> 9.9 ms and back, queued -> GPU-ready equal to the frame time (the GPU is the limit). Effects at 100%.
  Worst 15-s window 1% low: merge 103, merge with upstream's host switches off 122, pre-merge `lab` 99-105. The
  user's memory of ~125 FPS lows: fights where the burst landed less hard.
- **Single-frame stalls [V]: old, not from upstream.** One frame of 6.5-17 ms in a flat 237 FPS stretch: 2.8/min on
  the merge, 5.3/min with upstream's host switches off (`GOW3_TIMER_RES=0` etc.; the 15.6 ms timer makes them worse:
  keep them on), 2.0/min on `lab` (smaller there: none over 10 ms of 7, against 7 of 19 on the merge; too few to call).
  Each lands on a different stage (present thread, game submit -> stage A, recording).
- **WPR of three stalls (`stall-1.etl`, CPU profile, 45 s, 430 k events lost) [V]:**
  - **10.4 ms: TabTip.exe held a Windows kernel lock.** The present call (`vkQueuePresentKHR`, present_start ->
    presented 5.71 ms against 0.12) blocked with wait reason WrResource (an ERESOURCE, likely win32k's user lock) for
    5.4 ms; the game's window thread blocked on it for 8.45 ms; both were released by **TabTip.exe** (Touch Keyboard
    and Handwriting Panel). With one frame queued every other thread then waited (stage A, B, the recorder, the
    game's render thread: 4-7 ms off-CPU at once, cores idle). RTSS (whose `RTSSHooks64.dll` is in the game),
    the NVIDIA overlay and Explorer take the same lock, for microseconds. Text input is on only while typing in the
    menu, so the game does not invite TabTip in.
  - **6.7 ms: the present waited on the display.** Inside the present, ~2.4 ms of 0.45 ms "Executive" waits woken by
    DPCs: the flip queue full (the display not ready for another frame at 237 under 240 Hz VRR).
  - **6.8 ms: the game's render thread was late** with its next frame (submit gap 7.2 ms); the pipeline ran dry for
    ~1.5 ms. No other process involved.
- Threads in this build (by sampled functions): stage A = `ProcessGraphics` / `DrainDrawPipe` (spins), stage B =
  `DrawPipe::Run`, recorder = `Scheduler::RecorderThread`, present thread in `dxgkrnl`, the game's render thread in eboot
  code (0x8000xxxxx). Runtime addresses: subtract the load base (0x7ff609b90000 here) and add 0x140000000 for
  llvm-symbolizer.
- Next: more stalls to rank the causes (one TabTip stall out of three); a run with TabTip closed (the user's system,
  the user's call); then the render-thread-late kind (what the game waits on) and the GPU effects burst.
- **Steady-load slow frames (the user, 2026-10-30: "areas where the .1% lows are in the 160s, while the average is in
  the 200-240 range ... despite the load not changing at all. Why?").** Open. `research/tools/flip_slow_stages.py`
  on `t-m138-flip-1` 276-306 s: 44 of 6,984 frames over 1.25x their +-0.5 s median; the stage with the largest excess:
  stage A 18, the game's own frame (submit to submit) 15, B + recorder 10, GPU 1. No single stage. The excess is
  ~1-1.5 ms, about one 1 ms timer tick; the game's render thread wakes on timer DPCs about every 1 ms while it waits
  (stall-1.etl). `compat_sleep_ns` uses a high-resolution waitable timer; timed waits elsewhere (condition variables
  with a timeout, `WaitForSingleObject(ms)`, the guest's timed waits) round to the tick. Hypothesis to test: a timed
  wait on the frame path that lands one tick late. WPR's CPU profile has no CSwitch stacks (only samples and
  ReadyThread), so the wait sites are not in `stall-1.etl`: next capture with `xperf -on PROC_THREAD+LOADER+PROFILE+
  CSWITCH+DISPATCHER -stackwalk Profile+CSwitch+ReadyThread` in a steady heavy stretch.
- **The user (2026-10-30):** TabTip is a common Windows bug; the service can be disabled (not the port's problem).
  The display-wait stall: a slow frame in general. The GPU effects burst: effects resolution is the fix (default 75%),
  besides making the effects or the GPU work cheaper.

### N-28: stage B counters, the study's Step 0 (2026-10-30, launched by Claude with the user's go; `t-sb0-counters.log`, build `ae09fcc`, `GOW3_SECTIONS=1`)

Counters added in `ae09fcc` (stats only). Tool: `research/tools/sections_frames.py` (per-frame stage B sections of
heavy frames, and the render-state spikes). Heavy frames (>= 900 draws): 393 ordinary (4.37 ms, 1,168 draws) and 493
slow (10.0 ms, 1,397 draws; mostly the GPU-bound fight, flip_present 1.7 ms).
- **Ordinary heavy frame, stage B ms (sections on):** packet 3.19, draw 2.51, bind 0.84 (textures 0.56, buffers
  0.17), ObtainBuffer 0.42, vertex 0.39, **descriptors 0.37**, texset 0.22, begin render 0.18, texslow 0.18,
  **samplers 0.12**, dynamic 0.12, render state 0.09.
- **Descriptors (study item 2):** ~900 pushes a frame, 14.7-15.2 writes each (one RecordData per write + one). Go.
- **Samplers (item 3's cache):** 0.12 ms a frame. Go (low risk; key on `ta_bc_base` and `sampler_lod_bias` too).
- **Texture sets not kept (item 4):** of the sets the slow path drops, all but a handful contain the draw's own
  target: e.g. own colour target 7,430 and own depth target 6,541 against 14,076 "other key" misses; storage,
  written, rebind 0; registry changed 14-208. More colour than depth: not only depth sampled in place. 78 misses a
  heavy frame at ~2.3 us (texslow 0.18 ms): ~0.1-0.18 ms. Gate passed.
- **FindImage generation-only misses (item 10):** 3 per ordinary heavy frame, 9 per slow one (gate >= 50). Dropped.
- **Render-state spikes:** >= 0.5 ms in 7 of 886 heavy frames (0.8%; the study saw ~8% before the HZB fix and
  parking). All in `rs_target` -> FindImage (target lookups creating images, mostly at loads); cache lock waits
  0.00-0.06 ms. Closed: no lock problem.
- Not built: the joint S1 repeat predicate (item 3's second half), the particle-sim counters (item 8).

### N-29: ThinLTO on by default (2026-10-30, launched by Claude with the user's go; `t-lto-a1.log`, `t-lto-b.log`, same code `a855b18`)

Study item 6. `out/base` (LTO off) vs `out/lto` (`GOW3_LTO=ON`: CMake IPO, `-flto=thin` on all 360 compile lines,
lld; symbols still resolve with llvm-nm / llvm-symbolizer). Same heavy view, standing, sections on; tool
`research/tools/sections_per_draw.py`.
- **t-lto-a1 is partly invalid:** Claude built the next change during the run (20:06:07-44); the heavy view fell
  to 139-146 FPS for exactly that time (the user: "particularly bad for the first 30 seconds ... then it cleared
  up"). Only its frames after 20:06:45 count (110 heavy frames). Rule since: no builds or trace exports while a run
  is in progress.
- **Result:** stage B per draw, median / mean: packet 2.62 / 2.66 us (off) vs 2.44 / 2.74 (on), draw section
  2.07 / 2.15 vs 1.99 / 2.21. Median 4-7% better with LTO, mean ~3% worse: within run-to-run noise (camera angle).
  **The user: run-to-run variance, no downside to keeping it.** The third run (A2) was skipped.
- **Done:** `build.sh` and `research/tools/build-pdb.sh` default to `GOW3_LTO=ON` (`GOW3_LTO=OFF` switches it off).
  Exe 129 MB (150 MB without). PGO stays out (needs clang profile code, study item 6).

### N-30: bulk descriptor copy, A/B inside one launch (2026-10-30, launched by Claude with the user's go; `t-bulk-1.log`, build `ca5636f`, LTO)

Study item 2 (`e0c7566`, from the Bloodborne port): a push whose writes all point into the rasterizer's
`image_infos` / `buffer_infos` copies the writes and each array once (3 RecordData calls instead of ~16). Live
switch: second word of the toggle file, bit 1 (`Gow3Toggle2::BulkDescriptorCopy`); `research/tools/toggle-ab.ps1`
alternated it every 20 s while the user stood in one heavy view; `research/tools/toggle_ab_sections.py` splits the
frames by state (frames within 1 s of a switch skipped).
- **[V] On vs off (heavy frames, ~1,550 draws, 99 / 179 frames):** stage B descriptors 0.217 vs 0.337 us per draw
  median (0.222 vs 0.353 mean): **-0.12 us a draw, ~-0.18 ms of stage B a heavy frame** (the study: -0.1 to -0.2 ms;
  drop below 0.03 us). Draw section 1.88 vs 2.13 us median. Kept on by default.

### N-31: sampler handle memo, A/B inside one launch (2026-10-30, launched by Claude with the user's go; `t-sampler-1.log`, build `5c752e8`, LTO, bulk copy on)

Study item 3's sampler half (`5c752e8`): BindSamplers reuses a handle GetSampler returned in the current GC period
(per-thread direct-mapped memo keyed on the S#, border colour base, depth, LOD bias); the first use each period
still goes through GetSampler (LRU touch; the sampler GC keeps a touched sampler >= 16 periods). Live switch:
second toggle word, bit 2; `toggle-ab.ps1` every 20 s, one heavy view.
- **[V] On vs off (heavy frames, ~1,490 draws, 188 / 208 frames):** stage B samplers 0.041 vs 0.126 us per draw
  median (0.041 vs 0.129 mean): **-0.085 us a draw, ~-0.13 ms of stage B a heavy frame**. Draw section 1.86 vs
  1.97 us median.

### N-32: ring reuse retest, A/B inside one launch (2026-10-30, launched by Claude with the user's go; `t-ring-1`, build `9fb2d6c`, `-NoStats`, flip trace `research-data\flip\t-ring-1.csv`)

`GOW3_RING_REUSE=1` with the stamp fix (N-16); the second toggle word's bit 4 switched reuse off live every 20 s
(`toggle-ab.ps1`); `research/tools/flip_toggle_ab.py` splits the trace by phase (1 s after each switch skipped).
- **[V] No stuck ring:** no "Constant ring ... found it full" report in the whole run.
- **[V] Steady part (20:39:28-20:44, 8 on / 7 off phases):** 1% low ~188 on vs ~179 off (each of the last six on
  phases 184-185 vs 169-175 for the off phases between them), 0.1% low ~153 vs ~145, mean frame ~4.34 vs ~4.39 ms.
  The user's earlier impression (better lows with reuse) holds.
- **First ~80 s:** bursts of > 9 ms frames in both states (on 90 and 15, off 45 frames): the scene (to confirm with
  the user), not obviously reuse. N-15's panning spikes: to confirm.
- **`t-ring-2` (reuse on all run, `-NoStats`, flip trace; the user panned the heavy area until 20:54:30, then the
  fight) [V]:** heavy area 20:51:17-20:54:27: 0.1% low 170-190 in most 5-s windows (1% 180-210); the user: "the .1%
  lows in the heavy area are all the way up in the 185 range. So they're legitimately higher." 7 frames > 8 ms in
  ~3 min (7-44 s apart), causes mixed (present call 6 ms; GPU 7-9 ms; present thread late 5.6-7.2 ms; stage A late
  8-9 ms); no N-15 runs of 9-10 ms frames; no full ring. Fight: worst 5-s 1% low ~115 (8.7-8.8 ms GPU bursts).
- **The user's "really large spike every 5 seconds or so": not in the present timing.** Frames > 5.5 / 6 ms have no
  phase preference at 1, 2, 4, 5 or 10 s periods (max/mean 1.6-2.9 on 14-50 frames, i.e. flat). Either after the
  present (display / DWM / VRR) or in the graph used. Open.
- **The user, playing after N-32 without any logging or trace (2026-10-30):** "without logging, I didn't see the
  spikes, and framestimes were generally better. The heavy area pan had the framerate close to 200" (with
  `frames_queued=2`, which absorbs part of a single late frame). The flip trace itself is a suspect for some of
  N-27's isolated spikes: ~1,800 lines a second under one mutex taken by every stage, `fflush` every 2,048 lines on
  whichever thread notes. Before chasing those spikes again: buffer the trace in memory and write it at exit.
