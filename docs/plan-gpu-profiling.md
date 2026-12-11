# GPU profiling: where the 1 % / 0.1 % lows go (branch gpu-profiling, 2026-12-05)

Branch `gpu-profiling` (from `dt-bank-vrr`) holds profiling code we may not keep; findings and fixes go back to the
main line case by case. Related: the transfer audit in plan-work-queue.md ("Current order" item 2), design-dt-bank-vrr.md
(5b: GPU-bound display gaps), plan-frame-pacing.md N-1 / N-2 (the October Nsight runs).

## Why now (the user, 2026-12-05)

- The average sits at the cap; the 1 % / 0.1 % lows are the biggest remaining variance.
- GPU usage at 99 % does not mean nothing is left: the DXGI priority fix (card present/queue-priority) raised the
  average and the 0.1 % lows together without touching any shader.
- The averages and lows have gone up a lot since the October readback / profiler work, so items that looked like
  small wins then (a few tenths of a millisecond, pass breaks, readback waits) may now be a large part of what is left.

## What the October runs found (old builds; re-measure)

- N-1, Nsight Systems, a fight: in the slow frames the GPU worked harder (GPU workload 9.9 ms vs 5.7), not idle; stage B
  waited 2.6 ms a slow frame on the GPU; SM issue 43 %. Overhead high (6.4 ms frames vs ~5).
- N-2, Nsight Graphics GPU Trace: the front end waiting for idle 44-66 % of each fight frame; GPU active time flat while
  frame length varied (idle 0.3-3.7 ms). Led to the barrier work (lean-barriers, narrow-image-stages, ...).
- 2026-12-05 (PresentMon, design-dt-bank-vrr.md 5b): GPU-bound at the Graveyard spot in release too (GPU active 4.30 ms
  vs the cap's 4.22); displayed gaps follow GPU completion (sd ~0.22 ms).

## Built on this branch

- **Debug labels** on the port's own work (`Runtime::Label`, vk_runtime.cpp; dev build only, compiled out of release):
  every buffer copy by kind (`buffer upload`, `buffer upload (precise CPU write)`, `buffer download`, `page table
  upload`, `guest DMA copy`, `HLE copy shader`), buffer fills, image uploads / readbacks / copies / resolves / mip and
  depth-stencil copies (format, size), and every barrier batch (image count, + memory, "ends a pass", the call site).
  Each label spans the transfer's own barrier flush. Colours: uploads green, downloads red, copies blue, barriers
  yellow.
- `GOW3_VK_HOST_MARKERS=1`: only these labels (and the existing host-pass markers). `GOW3_VK_MARKERS=1` also turns on
  the game's own markers, which drain the draw pipe at each one: fine for GPU Trace (per-pass GPU time), wrong for
  timing captures.
- `research/tools/run-game.ps1`: `-Dev` (the dev exe through GOW3_PROBE, as the launcher's Development build),
  `-Labels` (host labels; `-Labels Guest` adds the game's markers), `-Game` (default the launcher's
  `E:\MediEvil\CUSA11227-0102`; the old default pointed at a folder no longer used). Profiling runs need `-NoStats`.
  Launcher-only settings (its app settings, not medievil.ini) are not applied by this script.

## Runs (each needs the user's go; an administrator PowerShell)

1. **Nsight Systems**, Graveyard spot (as the dt-bank runs), ~10 s still then panning:
   `run-game.ps1 -Nsys -Dev -Labels Host -NoStats -Tag nsys-graveyard-1`; F9 starts / stops the capture.
   Per slow frame (present to present at the 1 % / 0.1 % tail): GPU idle waiting for our submission (CPU side), our
   threads blocked on fences / readbacks (sync), or longer GPU work (and which labelled transfers and barriers sit in
   it). Notes: Reflex is off in this mode (precaution from N-1); the WDDM trace stays off (hangs `nsys stop`).
2. **Nsight Graphics GPU Trace**, same view: `run-game.ps1 -Ngfx -Dev -Labels Guest -NoStats -Tag ngfx-graveyard-1`;
   F11 traces 5 frames. Per pass: GPU time, wait-for-idle, SM occupancy; what each of our copies and barriers costs
   on the GPU, and the pass breaks around them. (Clocks locked to base, VSync forced off.)
3. Then the transfer audit's counters (dead readbacks, redundant uploads) if the captures point at transfers.

## First captures (2026-12-05 18:56-19:05, the Graveyard spot, dev build, SDR swapchain) [run]

Nsight Systems `nsys-graveyard-1-1` (20 s still + panning; the second capture was lost: the game closed before F9),
exported to `research-data\nsys\nsys-graveyard-1-1.sqlite` (2.9 GB); GPU Trace `ngfx-graveyard-1` (two traces, the
first exported to `BASE\*.xls`). Both with the frame trace and the dev View capture on (extra-env), Nsight Systems
without Reflex (the script's precaution), GPU Trace with Reflex and `-Labels Guest`.

- **Tracing cost**: Nsight Systems' Vulkan API trace (4.0 M `vkCmdBindPipeline` calls in 20 s) halved the frame rate
  (2,420 presents in 20 s, ~121 FPS; the GPU idle 48 % of the time waiting for the CPU side). Its frame-to-frame timing
  says nothing about the lows at the cap; the GPU's own work per frame is usable.
- **The GPU's work per frame is steady**: one large submission per frame (plus a 0.03 ms one), 4.44 ms median at
  2.79 GHz; p1 4.21, p99 4.54, p99.9 4.72, max 4.82 ms (n = 2,418). The slowest 5 % look like the rest (graphics engine
  96 %, SMs active 76 %, SM issue 31 %, the same warps, DRAM and PCIe): no heavier kind of frame in this view. So at the
  cap the low frames are not heavier GPU frames; they come from gaps (the GPU waiting for a submission) or from the
  frame time sitting just above the cap (4.30 ms GPU active against 4.22 in release, design-dt-bank-vrr.md 5b).
- **Room inside the "96 % busy"**: SMs active 76 % (24 % of the time with no warps on an SM), 40 % of warp slots unused
  in active SMs, SM issue 31 %. GPU Trace (clocks locked at 2.2 GHz, 5 frames): the front end stalled waiting for the
  pipeline to drain 28-30 % of each frame, **363-378 "go idle" drains a frame** (October's N-2: 44-66 %). About 125
  labelled barrier batches a frame (the labels show the call site). Fewer or narrower barriers / pass breaks is the
  lever that lowers the 4.3-4.4 ms itself; below the cap's 4.22 the limiter holds the pace and the display gaps even
  out [inferred].
- **PCIe**: ~129,000 CPU write requests a frame into GPU memory through BAR1 (resizable BAR), host-to-GPU traffic
  ~11 % of the link during the frame and ~7 % even while the GPU idles; GPU Trace counts ~25 MB a frame each way. The
  CPU writes that much into VRAM every frame (the constant ring / stream buffers in device-local host-visible memory
  [inferred: which buffers is not shown]): a CPU-side cost on our threads, the transfer audit's first target
  (redundant uploads). GPU-to-host traffic is small (~1.5 %).
- **Labels**: in GPU Trace (named ranges: `buffer upload 4096 B in 1 region(s)`, `barriers: 3 image(s) + memory
  vk_rasterizer.cpp:1461`); Nsight Systems' Vulkan trace does not record command-buffer labels. The GPU Trace CSV
  exports give per-frame metrics reliably but not per-range durations (the event table's frame columns are not
  usable); per-range work needs the trace opened in Nsight Graphics, or a GPU Trace with `-Labels Host` (the per-draw
  game markers multiply the ranges and drain our pipe at each draw).

### GPU Trace with only our labels (2026-12-05 19:23, `ngfx-graveyard-2`, Reflex, SDR) [run]

Per frame (5 frames, clocks locked ~2.2 GHz): GPU frame 6.5-7.1 ms, graphics engine active 78-84 %, **front end
waiting for a drain 33-36 %, 345-351 "go idle" drains**, PCIe ~15-24 MB read / ~22 MB written. (With the game's
markers, run 1: 62-71 % active, 28-30 % drain waits, 363-378 drains.) Our rasterizer still labels each draw and
dispatch with host markers on (`gfx:<addr>:DrawIndex2`, ~970 a frame).

The event table's first column is the first frame's range times (they add up to 5.3 ms of its 6.5 ms; the later
columns are cumulative, not per frame). Frame 1, by our labels:

| Item | Count | GPU time |
|---|---|---|
| DLSS evaluate | 1 | 1.24 ms |
| barriers, vk_rasterizer.cpp:1461 (DrawRecord: resources a draw reads made readable; 44 end a render pass) | 72 (120 images) | 0.31 ms |
| buffer uploads | 22 | 0.20 ms |
| **stencil plane uploads (D32S8, CopyBufferToStencil)** | 3 | **0.17 ms** |
| barriers, vk_rasterizer.cpp:1810 (DispatchRecord, compute) | 35 (41 images) | 0.08 ms |
| barriers, vk_rasterizer.cpp:3900 (BeginRenderingFull: a target still bound as a texture; all end a pass) | 10 | 0.04 ms |
| other barrier sites (runtime copies, HDR, presenter, motion, upscaler) | 12 | 0.03 ms |
| image readbacks (R8G8B8A8, R32G32) | 2 | 0.02 ms |

- Our barrier batches hold 0.45 ms of GPU time and 129 of the ~345 drains: most drains come from elsewhere
  [inferred: render pass ends and starts, layout transitions inside BeginRendering, the per-draw timing of the trace
  itself; to check]. The 54 render pass breaks (44 + 10) cost more than their barrier time: each reloads and stores
  the 4K targets.
- Candidates: the stencil plane uploads (0.17 ms a frame for 3 uploads: what they are, whether they can stay on the
  GPU); the DrawRecord barriers that end a pass (whether the pass can be ordered or the read moved).

### Light Nsight Systems at the real frame rate (2026-12-05 20:11, `nsysl-graveyard-1-1`, release, Reflex, SDR) [run]

`-NsysLight` (GPU metrics at 20 kHz, context switches, no Vulkan API trace), 10 s at the Graveyard spot, lined up with
the frame trace (flip-trace-20261205-200859; both clocks are QPC-based: the session's `systemClockNs` and the trace's
`start` row). 2,305 presents: interval p50 4.374 ms, p99 4.657, p99.9 4.773, max 4.909 (229 FPS, 1 % low 215).

- The graphics engine is busy 98.4 % of the capture; it went idle only 268 times in 10 s, never longer than 0.5 ms.
  Inside the slowest 1 % of present intervals the GPU idled 0.004 ms on average (ordinary 0.001): **no gaps; nothing on
  the CPU side (our threads, sync, readbacks) delays a frame here.**
- The slowest 1 % (4.72 ms) have the same profile as ordinary frames (4.37): graphics engine 98.6 / 98.8 %, SMs active
  75.1 / 75.3 %, SM issue 30.6 / 30.4 %, unallocated warps 38.8 %, DRAM and PCIe equal, clocks equal (~2.77 GHz).
  They are frames with ~8 % more GPU work of the same kind.
- So at this spot the lows are the GPU cost per frame (4.37 ms against the cap's 4.22) and its +8 % tail. The
  headroom is efficiency inside the "99 % busy": SMs empty a quarter of the time, a third of the frame spent waiting on
  drains (GPU Trace). Savings there lower every frame, the slow ones included [inferred].

### Where the drains sit (`ngfx-graveyard-2`, the per-range table) [run]

`GPUTRACE_REGIMES.xls` lists every range of the 5 frames (5,793) with the front-end counters; summed and divided by 5
(per frame; front-end wait in cycles at ~2.2 GHz converted to ms):

| Inside | Drains | Front-end wait |
|---|---|---|
| draw ranges (`DrawIndex2`), all | 155 | 1.35 ms |
| - our barriers before draws (vk_rasterizer.cpp:1461) | 43 | 0.16 ms |
| - render targets bound as textures (:3900) | 12 | 0.02 ms |
| - buffer uploads / stencil plane uploads | 10 / 8 | 0.12 / 0.13 ms |
| - not inside any of our labels | ~80 | ~0.9 ms |
| compute dispatches (`DispatchDirect`, 44 a frame) | 37 | 0.36 ms |
| `DrawIndexAuto` | 14 | 0.14 ms |
| outside any labelled range | ~130 | - |

- The largest share is inside draws but outside our labels: [inferred] render pass ends / starts in DrawRecord (target
  loads, clears, layout transitions), not labelled yet.
- Compute dispatches drain almost every time (37 of 44): on NVIDIA a queue switching between graphics and compute
  usually waits for idle [inferred]; part of them are the game's async-compute work (`asc[0]` dispatches) run on our
  graphics queue.

### BAR writes (run 3, 2026-12-05 23:46, `nsysl-stats-graveyard-1-1`, dev, frame stats on) [run]

Frame stats ("Mapped writes per frame", steady over 80 s): stream buffer 2.92-2.99 MB, constant ring 3.24 MB (10.8 MB
more saved by ring reuse) written into VRAM through the BAR; staging uploads 2.78 MB and downloads 0.26 MB in system
memory. Nsight: 24.6 M BAR1 write requests a second at 235 FPS = 104,500 a frame, which is our 6.2 MB a frame in 64-byte
lines (6.2 MB / 64 B = ~97,000) plus a few thousand others: the BAR traffic is ours and write-combined. ~1.5 GB/s of
CPU writes into VRAM: CPU time on our threads, no GPU time; not behind the lows at this GPU-bound spot (run 2: no
gaps); relevant where the CPU limits (the Deck): the transfer audit's redundant-upload counter. (The run's export is
17 GB, `research-data\nsys\nsysl-stats-graveyard-1-1.sqlite`; delete when done.)

### Conclusions so far (the Graveyard spot, 4090, 237 cap)

1. The lows are GPU cost per frame: 4.37 ms ordinary, +8 % in the slowest 1 %, no gaps (run 2).
2. A third of the GPU frame is the front end waiting on ~345 drains; SMs sit empty a quarter of the time (runs 1, 2).
3. Our labelled barriers and transfers account for ~75 of the drains and ~0.45 ms (base clock); the biggest named
   items: barriers before draws that end a pass (44 a frame), the stencil plane uploads (3 a frame, 0.13 ms of waiting
   + 0.17 ms of copying), buffer uploads.
4. The rest: render pass starts / ends inside draws (to label) and graphics / compute switches (44 dispatches).

### GPU Trace with pass labels (2026-12-06 17:29 / 17:31, `ngfx-graveyard-3`, two traces, the second exported) [run]

Per frame: 330-343 drains, front end waiting 27-30 %, GPU frame 7.7-8.7 ms (base clock, labels on). The pass start /
end labels are in the trace file but not in the exports: GPU Trace exports only ranges that contain work (a draw, a
dispatch, a copy). So pass changes are attributed through the draws that contain them:
- **Draws holding one of our barriers / uploads: 47 a frame, with 71 drains of their own** besides the 49 inside the
  barrier labels (FlushBarriers ends the pass before its label begins): **the ~44 pass-breaking barriers before draws
  cost ~120 drains and ~0.7 ms of front-end waiting a frame** (base clock), the largest item.
- Only ~2 draws a frame drain with nothing labelled inside: the "~80 unlabelled inside draws" of run 1 were these pass
  breaks.
- Dispatch ranges: 43 a frame, 37 drains, 0.40 ms (as before).
- ~130 drains a frame outside any range [inferred]: pass ends between draws (stage A work such as WRITE_DATA /
  `InlineData`, event writes, waits ending the pass; their pass-end ranges are dropped from the export like the
  others). To count by cause: GOW3_PERF_DIAG (render pass ends by caller, pass switches by reason, reopened passes,
  barrier breaks by call site with image size / format), a CPU-side count with no GPU tool.
- Note: with host markers on, the per-draw labels (liverpool.cpp ScopeMarker) call `Scheduler::CommandBuffer()`, which
  syncs and switches to direct recording: labels stay in order, but recording is single-threaded while they are on
  (CPU timing differs; the GPU work is the same).

Frame 1 timeline (`ngfx-graveyard-2`, ranges in order): 926 draws, 748 under 2 us each, 405 of those in the first
10 % of the frame's GPU time (the early "rapid switching": tiny draws, per-draw state changes); the 44 dispatches in
10 runs (24, 6, 4, 3, 2, 1 x5) so only ~20 draw / compute switches, most dispatch drains are between consecutive
dispatches at our pre-dispatch barrier (often with a global memory barrier); DLSS one 1.38 ms range at ~57 %.

### Perf-diag run 1 (2026-12-06 17:45, `research/docs/data/perfdiag-graveyard-1.log`) [run]

- The wait-profile report (pass ends by caller, switches, reopens, barrier breaks) is printed from the frame-stats block
  (driver.cpp `WaitDiagnostics::Report`): `-NoStats` turned it off. Repeat without `-NoStats`.
- Stencil plane copies: depth 0x201e000000 (2880x1620), plane 0x201d000000 (5,111,808 bytes, format 1), written by
  compute shader `0x6846b3858ae55a9e`. Its IR (user/shader/dumps/cs_0x6846b3858ae55a9e.irprogram.txt) is a buffer fill
  (UE4 ClearUAV): thread i = group * 64 + local stores `cb0[0]` to element i while i < `cb0[1]` and i < user SGPR2. The
  value and count are in a constant buffer the game writes on the CPU: knowable at dispatch time. A second
  plane-sized writer (`0x19d3f95ae106783d`, at 0x2021000000) is noted but not copied.
- Readbacks: the 256x256 HZB results (served by the HZB shadow), two 1x1 R32G32 values (~115 copies a second each);
  0 CPU accesses while pending.

### Perf-diag run 2 (2026-12-06 17:50, `research/docs/data/perfdiag-graveyard-2.log`, dev, frame stats on) [run]

A 5 s window standing at the spot: 1,185 frames (237 FPS; frame median 4.22 ms, p99 4.28: this dev run held the cap
there). Per frame:
- Render pass ends ~40: 32 by FlushBarriers (vk_runtime.cpp:1157), ~2 by the stencil copy (:811), ~1 each from six
  other sites (one pass switch "same targets, other"; one pass reopened on the same targets after vk_rasterizer.cpp:1813).
- Barriers by image:
  - **~19 on one 2048x1024 R16F image with 11 mips**, alternating (vk_rasterizer.cpp:1461, feedback-loop layout, from
    all-graphics to colour output, 10 a frame) and (:3900, colour output to all-graphics, 9 a frame) [inferred: UE4's
    HZB build, each mip pass reading the previous mip of the same image]. Each mip is its own small pass (the target
    changes) and the read-after-write between mips is real; per-mip tracking could drop the write-after-read half (~10
    drains between tiny passes, small).
  - ~20 on the bloom / downsample chain (B10G11R11, 1920x1080 down to 30x34): each level a pass reading the previous one
    (real dependencies).
  - ~7 full-size targets (2880x1620 RGBA8, RGBA8 sRGB, RGBA16F, RG16, A2B10G10R10) to TransferDst for a transfer clear
    (vk_runtime.cpp:817) and then read as textures (:1461 TransferDst > ShaderReadOnly): each ends a pass and moves a
    large target in and out of the transfer layout. To look at.
  - D32S8 to TransferDst and back once or twice (the V4 stencil copy); 64x64 RGBA16F compute > fragment ~2-4.
- No single dominant pass-break fix on the draw side; the stencil change is the most concrete.

### The blips after loads (2026-12-06 20:51, release 20:36, stencil clear and bank on, frame trace + WPR Jitter) [run]

Flip trace flip-trace-20261206-205136 (460 s): slow frames (> 1.4x the 4.22 ms median) per 1,000 frames in the two long
stretches: ~5 in the first 10 s after an area loads, ~1 at 10-20 s, ~0-0.4 later (the user's guess: post-load work).
WPR ring `blips-graveyard-20261206-205645` (ETW 0-74.8 s = session ~228-303 s) holds the load at 233 s and four blips
after it; exports `research-data\wpr\blips-205645-w1..w4.csv`:

| Blip (after the 233 s load) | Frame | Where the time went |
|---|---|---|
| +5 s (flip 54093) | 10.5 ms | released on time; release -> present_start 10.0 ms: our present thread (8832) in `Swapchain::LatencySleep` (Reflex), ~10 x 1 ms timed waits |
| +11 s (55591) | 14.5 ms | release -> present_start 14.1 ms: one 14.0 ms wait in the Reflex sleep (normally ~3.7 ms, woken by the driver thread 21596) |
| +64 s (67968) | 12.2 ms | release -> present_start 11.8 ms: an 11.3 ms wait (WrAlertByThreadId) released by a system-only thread (8076): the same step, a driver-side wait (call not sampled) |
| +24 s (58489) | 9.7 ms | stage A waited 10.5 ms for stage B; stage B spent ~9 ms of a 13.3 ms frame yield-spinning in `PM4CmdWriteData::Address` (B1's WRITE_DATA wait for a deferred host copy) |

In the three present-side blips the GPU idles (PresentMon on 12-06: normal GPU work in every spike frame), the present
call itself is normal (0.12 ms), and the next frames' stage A / game thread wait ~13 ms on the backlog. So: **Reflex's
sleep (or a driver wait in the same step) holding a frame 10-14 ms**, mostly in the seconds after a load [inferred:
Reflex's pacing model disturbed by the load's long frames]; and **one WRITE_DATA wait on a deferred host copy**
[inferred: streaming copies after the load].

**Precise instead of Reflex (2026-12-08 18:54, flip-trace-20261208-185410, low queue priority on): the blips stay.**
12 isolated blips in 161 s (mostly 6-10 ms, one 15.5), nearly all 0-25 s after a load; the first stage to fall
behind: stage A reaching the flip 6, the present step before the call 4, the game's submit 1, the present call 1.
The user: Precise is worse; GPU usage drops at the blips (the GPU starves); with the DXGI priority fix off as well it
"goes crazy" (later runs, no frame trace). So not Reflex: several of our threads are held in the same seconds after a
load while the GPU starves; under Reflex the hold showed in its sleep because the present thread waits there
[inferred]. Candidates below the game and our pipeline: WDDM video-memory residency / paging after the load's
streaming (dxgkrnl took over the DPCs at the 12-06 blips), or the NVIDIA DXGI present path (worse without the
priority fix). Next: WPR `JitterGpu` (DxgKrnl queue packets, video-memory work, disk I/O / hard faults) around
post-load blips; the etw tools need a reader for the DxgKrnl packets.

**JitterGpu capture (2026-12-08 22:59, Reflex, low priority; flip-trace-20261208-225901; WPR
`blips-gpu-20261208-230005 / 230105 / 230418`, 24 isolated blips mapped; exports `blipsgpu-230105-b1..b3.csv`; new
tool `research/tools/etw_gpu_packets.py`, DxgKrnl queue packets by context):**
- No other process's GPU work and no paging context in the blip windows: every context is the game's. During the
  21.7 ms blip the game queued ~50 GPU packets in 25 ms against ~170 normally (hardware-queue progress events 22 vs
  ~117): the GPU starves because our process stops submitting, not because Windows or the driver holds it.
- ETW 8.38 (21.7 ms, 2 s after a load): stage A late 25 ms; it waited 8.0 + 7.4 + 6.9 ms, each time released by a
  thread in `Shader::TranslateProgram` (GCN -> IR -> SPIR-V, async jobs with a promise): **stage A waits for the
  translation of shaders seen for the first time this session.**
- ETW 4.33 (14.7 ms): the game's own submit 19 ms late (stage A's 14 ms wait ended by the game's submit thread,
  `GnmDriver::PerformSubmit`): the game's render side was late, our pipeline idle.
- ETW 25.48 (13.9 ms): stage A late 17.5 ms; stage A and stage B each waited ~15 ms and were released by the other; the
  root is not visible here.
- Why first-use translation: the log says "Pipeline startup: on demand, no bulk warm-up" (the Vulkan pipelines come
  from the binary cache: "256 hits, 0 compiled, restore 2.323 ms"), but GCN -> SPIR-V translation runs at each
  shader's first use in a session. The background warm-up exists (vk_pipeline_serialization.cpp, launcher settings
  `background_warmup` / `parallel_warmup`) but MediEvil is kept on demand (vk_presenter.cpp: the warm-up "drew levels
  black with red outlines", the Graveyard, 2026-10-29, validation: descriptor layouts missing bindings).
- So the post-load blips have several causes: first-use shader translation (fixable on our side: a working warm-up, or
  a disk cache of translated programs), the game's own late submits, Reflex's sleep holding the present (12-06; may be
  the same starvation seen from the present thread), a WRITE_DATA wait on a host copy (12-06), and one stage A / B
  mutual wait.

**Warm-up re-enabled (2026-12-08 / 09; card caches/pipeline-warmup):** the on-demand start came from upstream's
`d31e360` (merged 2026-10-20), not from us. `GOW3_PIPELINE_WARMUP=1` (build 23:26): the post-load blips gone (the
user), warm-up 1,081 of 1,121 pipelines in 1.73 s; but volumetric fog missing (the map, Dan's crypt) until the user
cleared the shader cache: translations from older builds, unused while every session translated on demand, came
back through the warm-up. After a fresh cache: fog right, no blips on the second start (the user). Fix built
2026-12-09 00:27: the warm-up on by default (launcher "Prepare saved shaders at start") and a build-time
fingerprint of the translator's sources that rebuilds a cache written by another translator.
That was not the cause (2026-12-09): the fog broke again on a warmed start from a cache the same build had just
written. Found: warmed pipelines took the fetch shader of their last stage, none in the 13 pipelines with a geometry
stage (UE4's volume-slice passes: volumetric fog, the translucency lighting volume), so they drew without vertex
layout or offsets; a race against the game's own build of the same pipeline decided which one a session used. Also
fits the map screen's "exploded vertex". Fix built 2026-12-10 21:58, with a dev check `GOW3_WARMUP_VERIFY=1`
(card caches/pipeline-warmup).

Earlier candidates: (a) a launch with the Precise limiter instead of Reflex, same routine: do the post-load blips go (done: they stay);
(b) cap the Reflex sleep's wait (`Swapchain::LatencySleep` waits up to 100 ms) at ~1.5 frame periods; (c) the WRITE_DATA
wait: which host copies, how large (wait-site / copy diagnostics).

### Next (proposed)

0. (done: perf-diag run 2 above) A dev run with `GOW3_PERF_DIAG=1` (launcher Diagnostics) at the spot: pass ends by caller, pass switches by reason,
   reopened passes, barrier breaks by call site and image: what the 44 pass-breaking barriers are (which images, which
   passes) and what ends passes between draws.
1. (done 2026-12-06: labels built; the pass ranges are dropped by GPU Trace's export) Label render pass begin / end (with the reason a pass ended: barrier, target change, copy, dispatch) and run GPU
   Trace again: attribute the ~80 + ~130 unlabelled drains.
2. The stencil plane uploads: what writes the stencil plane each frame (card stage-b/v4) and whether it can stay on
   the GPU (a fragment pass with stencil export instead of buffer -> image copy).
3. Dispatch drains: whether the async-compute dispatches can go to a compute queue, or be grouped to switch less.

### Earlier proposal (before runs 1-3)

1. GPU Trace again with `-Labels Host` (no per-draw game markers): our barrier and transfer ranges by call site, opened
   in Nsight Graphics (the user) or exported; rank the barrier call sites by count and drain time.
2. A light Nsight Systems capture for gaps at the real frame rate: no Vulkan API trace (GPU metrics + context switches
   + OS runtime), aligned with the flip trace; the GPU's idle stretches and what our threads were doing then.
3. The BAR1 writes: count bytes written per buffer type per frame (constant ring, stream buffer, staging), then the
   redundant-upload counter (transfer audit).

## Status

- 2026-12-05: labels and script built (release and dev 16:59; the release exe carries none of the label strings).
  Not run.
