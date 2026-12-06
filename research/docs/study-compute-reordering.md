# Study: reordering / batching the game's compute dispatches against its draws (2026-12-06)

Status: research only (branch `gpu-profiling` at `755b386`). Nothing built, launched or committed. Parent:
[plan-gpu-profiling.md](plan-gpu-profiling.md) ("Next (proposed)" item 3: dispatch drains). Read with
[gpu-threading-reference.md](gpu-threading-reference.md) before any code change.

Markers: **[code]** read in this repo (file:line), **[trace]** from the GPU Trace / RenderDoc data named in place,
**[log]** from a run log, **[doc]** outside documentation (source given), **[inferred]** reasoning, not checked.

Data used:
- GPU Trace `ngfx-graveyard-2` (RTX 4090, clocks locked ~2.2 GHz, only our labels), per-range table
  `D:\MediEvil-archive\research-data\ngfx\ngfx-graveyard-2\BASE\GPUTRACE_REGIMES.xls`. Re-read here with a
  throw-away script in the session scratchpad (not kept; method: split the file on `\n`, take the first of each
  metric's 5 columns for `fe__output_ops_cmd_go_idle_queue_sync.sum`, `fe__cycles_stalled_cmd_wfi_queue_sync.sum`,
  `gpc__cycles_elapsed.avg`, group consecutive `DispatchDirect` ranges between draw ranges; top-level ranges only: a parent range's counters include its nested ranges, so summing
  both double counts; the plan's "37 drains / 0.36 ms in dispatches" is the top-level sum and is reproduced below).
- RenderDoc frame B of the heavy-view study (`renderdoc\heavy-analysis\dump-42818.json`, October build, native 4K,
  no DLSS): which resources each dispatch binds and which barriers precede it (`scratchpad\disp_runs.py`).
  Older barrier code (before narrow-image-stages): the barrier *contents* are dated, the resource lists are not.
  (Read with a throw-away script: per `Dispatch` action, its `vkCmdBindPipeline` / `vkCmdPushDescriptorSet` /
  `vkCmdPipelineBarrier2` calls and the texture `usage` entries at its event id.)
- Strings in the 01.02 eboot (`E:\MediEvil\CUSA11227-0102\eboot.bin`, UTF-16 cvar names and help texts).

## Summary

- **Every guest dispatch, graphics ring or async ring, is recorded into the one Vulkan graphics queue, in stage A's
  decode order** [code]. The game's own sync packets (EVENT_WRITE flushes, ACQUIRE_MEM, EOS CS_DONE) are dropped;
  our barriers come only from our resource tracking [code]. GCN overlaps graphics-ring dispatches with surrounding
  draws and with each other unless the game asks for a wait [doc/inferred]; NVIDIA runs compute and graphics of one
  queue serially [trace/inferred]. So the port is stricter than the console in two ways: it serialises every
  dispatch against the draws around it, and it puts a barrier between dependent-looking dispatches the game may
  have let overlap.
- **The drain *count* and the drain *cost* sit in different places** [trace, per frame, 2.2 GHz]:
  - 15 of the 37 drains in dispatch ranges come from one run of 24 one-group dispatches (UE4's HZB occlusion bounds
    upload, [inferred]). Each has an image write-after-write barrier on one of two 256x256 RGBA32 images. Together
    they cost only 0.019 ms of front-end wait and 0.115 ms of range time.
  - Most of the 0.36 ms of front-end wait is in four dispatches that follow heavy graphics work: 0.10, 0.06, 0.06 and
    0.06 ms. During those waits no pixel or vertex warps are active: the dispatch runs alone at 10-50 % SM throughput.
    That is serialisation, not the barrier itself. Reordering inside the queue cannot remove it; only overlap with
    graphics work (an async compute queue) can.
  - The light-grid injection dispatch runs for 0.13 ms at 4 % SM throughput. Its first consumer, volumetric fog,
    comes after the prepass, HZB and shadow depths [trace/inferred]. It is the best candidate for overlap.
- **Batching or deferring dispatches inside the queue (option b) gains little on NVIDIA**: it removes a few pass
  ends, but the dispatches still run alone. Reordering draws (c) is not worth it. Moving work to a compute queue (a)
  has the real upside, roughly 0.1-0.4 ms a frame at the base clock as a ceiling [inferred]. It is also a large
  change: cross-queue semaphores, a mid-frame submit split, exclusive images and rings, labels and readbacks.
- **Recommended**: first the instrumentation `GOW3_DISPATCH_DEPS` (dev build only, no behaviour change). Then, as
  the first behaviour switch, `GOW3_DISPATCH_OVERLAP`: skip the compute-to-compute write-after-write image barrier
  where the game put no compute sync between the two dispatches (the GCN overlap the game was written for). It is
  small, local and easy to A/B in GPU Trace. Expected: about 15 fewer drains a frame and at most ~0.1 ms of range
  time at the base clock; FPS gain within noise (≤ ~2 %). The async light grid (`GOW3_ASYNC_LIGHT_GRID`) comes after,
  gated by what the instrumentation shows.

## 1. How a dispatch flows through the port today

### 1.1 Graphics ring (DCB)

1. **Stage A decode** (`Liverpool::ProcessGraphics`, the GPU command processor thread). `DISPATCH_DIRECT` copies the
   group counts and initiator into the CS registers and calls `Rasterizer::DispatchDirect` inside a
   `gfx:<addr>:DispatchDirect` scope marker [code liverpool.cpp:1643-1660]. `DISPATCH_INDIRECT` works the same way
   with the indirect arguments [code liverpool.cpp:1662-1680]. These opcodes are on the list that does not drain the
   draw pipe ("handed over like draws (PipelinedDispatch)") [code liverpool.cpp:425-457].
2. **Hand-over** (`Rasterizer::DispatchDirect`). With the draw pipe on and toggle `PipelinedDispatch` (bit 40) not
   set, stage A selects the compute pipeline and posts a packet through `PostDraw(pipeline, ..., &CsRegs())`
   [code vk_rasterizer.cpp:1752-1769, gow3_toggles.h:58]. PostDraw snapshots the dirty register blocks and copies
   the constant buffers into the constant ring on stage A [code vk_rasterizer.cpp:899-940]. With the toggle set,
   stage A drains the pipe and records the dispatch itself.
3. **Stage B record** (draw recording thread). A packet carrying CS registers goes to `DispatchRecord`
   [code vk_rasterizer.cpp:1150-1163]. Then [code vk_rasterizer.cpp:1771-1833]:
   - `PopPendingOperations`, `BeforeRecord`.
   - The hooks that observe dispatches, in stream order: `upscaler->OnDispatch(cs.pgm_hash)` (:1791-1793),
     `ExecuteShaderHLE` (:1794-1796), and `ObserveFrameMap` (:1797-1803; U4: DLSS writes the TAAU dispatch's output
     and the dispatch is not recorded; GPU Trace shows `nv.ngx.dlss.Evaluate` nested in that dispatch's range).
   - `BindResources` (:1805). This first runs the HLE recognisers that replace whole dispatches (`IsComputeImageCopy`,
     `IsComputeMetaClear`, `IsComputeImageClear`), then the V4 hook `NoteStencilPlaneWrites`
     [code vk_rasterizer.cpp:2073-2079, 2479-2625, 2440]. Buffers: each storage buffer is obtained, written ones
     invalidate aliased images, and `needs_barrier |= runtime.IsBufferAccessed(buffer, offset, size, is_written)`
     [code :2785-2790]. Images: storage images go to `eGeneral` with ShaderRead|ShaderWrite at the compute stage,
     sampled images to a read layout [code :3155-3180, :2853-2865].
   - `if (needs_barrier) runtime.FlushBarriers()` (:1809-1811), then `scheduler.EndRendering()` (:1813). Every
     dispatch ends an open render pass.
   - The bind-pipeline and dispatch commands are recorded (:1826-1829). `ResetBindings(true)` records every bound
     buffer as accessed at the compute stage (:1832, :2415-2431).
4. **Submit**: one queue. `Scheduler::Flush` submits to `instance.GetGraphicsQueue()` [code vk_scheduler.cpp:1052].
   The device has the graphics family queue plus, with D3, one queue of a compute-only family used only for
   readbacks (`GOW3_READBACK_QUEUE`) [code vk_instance.cpp:557-583, 861-864]. The sparse arenas are created
   CONCURRENT across those two families [code buffer.cpp:133-140, buffer_cache.cpp:700-711]. The stream buffer,
   constant ring and images are EXCLUSIVE to the graphics family [code buffer.cpp:131, buffer_cache.cpp:687-688,
   vk_constant_ring.h:42].

### 1.2 Barriers (how `needs_barrier` is decided and what a flush records)

- **Buffers** (DXVK-style tracker). `AccessBuffer` inserts each accessed range as Read and/or Write since the last
  flush. Reads are rounded to 4 KiB unless toggle `CoarseReadTracking` is set [code vk_runtime.cpp:1014-1068,
  gow3_toggles.h:41]. `IsBufferAccessed` reports a hazard when the new range overlaps a pending write; for a write,
  a pending read counts too [code :1000-1012]. The decision is range-precise apart from the 4 KiB read rounding.
- **The barrier is global**. Every `AccessBuffer`, reads included, ORs its stage into one memory barrier's
  `srcStageMask`, with `dstStageMask = ALL_COMMANDS` and dst access MEMORY_READ|WRITE [code vk_runtime.cpp:121-123,
  1066-1067]. A flush records that memory barrier whenever anything was accessed since the last flush, plus all
  pending image barriers, in one `vkCmdPipelineBarrier2` [code :1102-1189]. That explains why almost every label
  reads "N image(s) + memory": the memory part usually rides along with an image barrier and is not the trigger.
- **Images**. `Image::GetBarriers` emits a barrier when the layout or access mask changes, after any write, or when
  the earlier reader's stage does not cover the new one; read-after-read is skipped under `SkipReadBarriers`
  [code image.cpp:593-745]. Compute storage writes are tracked per image or subresource, never per texel region. So
  two dispatches writing the same storage image always get a write-after-write barrier, even when they write
  disjoint texels [code image.cpp:656, 717].
- **Render pass ends**. `Scheduler::EndRendering` ends dynamic rendering (now labelled "pass end: …" in dev builds)
  [code vk_scheduler.cpp:237-264]. `FlushBarriers` ends the pass first [code vk_runtime.cpp:1166].
- **Where the barrier's cost lands**. GPU Trace shows large front-end waits inside dispatch ranges but outside the
  nested "barriers:" label. Dispatch row 919 waits 207k cycles; its barrier label holds 1.6k. [inferred] NVIDIA's
  driver applies a barrier lazily at the next draw or dispatch, so label-based attribution under-counts barriers.
  That may also explain the "~80 drains inside draws but outside our labels" in plan-gpu-profiling.md.

### 1.3 Async compute rings (ASC)

- `SubmitAsc` queues a `ProcessCompute` coroutine per virtual queue [code liverpool.cpp:2458-2477]. The command
  processor thread runs the graphics and ASC coroutines round-robin, switching at their yield points
  (`curr_qid = (curr_qid + 1) % num_mapped_queues`) [code liverpool.cpp:200-235].
- `ProcessCompute` drains the draw pipe before **every** ASC packet (`DrainDrawPipe(ReasonCompute)`) [code
  liverpool.cpp:2057-2060]. Its dispatches go to the same `Rasterizer::DispatchDirect`, labelled
  `asc[N]:<addr>:DispatchDirect` [code :2213-2237]. They land in the single graphics command stream at whatever point
  the round-robin reaches them. Card `compute-drains-pipelined` (rejected) covers the CPU side of those drains.
- WRITE_DATA, RELEASE_MEM and WAIT_REG_MEM on the ASC ring wait for host copies and deferred signals; RELEASE_MEM
  goes through `SignalAfterGpu` under `GOW3_GPU_FENCES` [code :2258-2372]. ACQUIRE_MEM and EVENT_WRITE are dropped
  (counted under stats only) [code :2167-2175, :2373-2376].
- One ASC dispatch a frame in the trace: `asc[0]` inside the second dispatch run, with a 4-image barrier [trace rows
  257-258]. [inferred, strong] It is UE4's translucency lighting volume clear. The eboot has
  `r.EnableAsyncComputeTranslucencyLightingVolumeClear` ("Whether to clear the translucency lighting volume using
  async compute.") and the fences `TranslucencyLightingVolumeClearBegin/EndComputeFence` [code: eboot strings]. The
  October capture's P1615 (16,16,16) writes four 64³ RGBA16F images, which matches the 4-image barrier [trace
  RenderDoc B eid 17669]. Its position in our stream differs between that capture and the trace, as expected from
  the round-robin.

### 1.4 What the frame's dispatches are (graveyard, per frame, 5 frames averaged)

The trace's 44 dispatches form 10 runs between draws [trace]. The table reads `GPUTRACE_REGIMES.xls` top-level
ranges: front-end wait-for-idle cycles ("wfi"), "go idle" ops, range length, and SM throughput / CS warps of one
representative range. Identities are mapped from RenderDoc frame B (pipeline id, groups, bound resources) and eboot
shader / cvar names [inferred unless stated].

| # | Dispatches | Probably | Our barriers | Drains | wfi (ms @2.2 GHz) | Range (ms) | Note |
|---|---|---|---|---|---|---|---|
| 0 | 1 | stencil-plane clear: P1437 (32640,1,1) fills 8,355,840 B = the 4K stencil plane (V4 copies it later) | 0 | 0.0 | 0.008 | 0.014 | after the particle sim; ps warps 0 in the range |
| 1 | 5 + 1 ASC | 3 x P1437 buffer clears; LightGridInjection (15x9x8 groups = 4K / 64 px x 32 slices, 4x4x4 groups) and LightGridCompact; ASC translucency volume clear | 3 (memory only, plus 4 images for the ASC one) | 1.6 | 0.013 | 0.162 | inject: 0.13 ms at **4 % SM**, 17 % CS warps (row 252) |
| 2 | **24** | P1592 (1,1,1), alternately writing two 256x256 RGBA32 storage images; 32 B + 1 KiB constants each: UE4 HZB occlusion bounds (center / extent) upload | 24 x "1 image(s) + memory" | **15.4** | 0.019 | 0.115 | write-after-write on the same image every second dispatch |
| 3 | 1 | P1589 (32,32,1): HZB test, 256² RGBA8 -> 256² RGBA8, then the readback copy | 1 | 1.6 | 0.002 | 0.007 | |
| 4 | 3 | volumetric fog: material setup, light scattering, final integration (60x34x16 groups = 240x136x64 at GridPixelSize 16) | 3 | 4.2 | 0.026 | 0.184 | real read-after-write chain; light scattering reads the light-grid buffers |
| 5 | 4 | stencil-plane clear, P1628 (1,1,1), a buffer clear, P1655 (240,135,1) reading D32S8 and writing 1920x1080 RG16F | 2.2 | 3.0 | **0.056** | 0.080 | P1655: 50 % SM, ps 0 |
| 6 | 2 | buffer clear + P1530 (240,135,1), same shape as P1655, before translucency | 1 | 1.8 | **0.100** | 0.124 | P1530: 40 % SM, ps 0 |
| 7 | 1 | TAA(U) dispatch, DLSS evaluates inside it | 2 | 6.4 | 0.064 | 1.356 | do not touch (U4) |
| 8 | 1 | post-process compute after DLSS (unknown; histogram?) | 1 | 2.4 | **0.063** | 0.081 | 9 % SM, 23 % CS warps |
| 9 | 1 | late small dispatch | 0 | 0.4 | 0.005 | 0.021 | |
| | **44** | | | **36.8** | **0.357** | | the plan's 37 / 0.36 ms |

Readings [trace]:
- Back-to-back dispatches with no barrier overlap on NVIDIA. The three clears at rows 249-251 take 7.7k, 2.1k and
  0.4k cycles.
- A dispatch after draws with no barrier of ours costs little: rows 88 and 802 show 18-25k cycles of wait and 0 go
  idle.
- The expensive dispatch ranges (rows 807, 919, 1086) show **no pixel or vertex warps at all** (ps = 0, vtg = 0) and
  wfi close to the range length. The front end waits while the dispatch runs alone at 10-50 % SM throughput. Nothing
  overlaps the dispatch.
- In the October capture (no DLSS) the same runs are [1, 5, 24, 1, 3, 1, 4, 1, 2, 2]. The run of 24 and its 24
  barriers are the same [trace RenderDoc B eids 8617-8732].

## 2. The ordering contract

### 2.1 What PM4 / GCN guarantees

- The command processor reads a ring in order. A DISPATCH_DIRECT launches waves and the CP moves on; it does **not**
  wait for earlier draws or dispatches to finish. Graphics and compute waves from one ring share the CUs and can run
  at the same time. Ordering and visibility come only from explicit packets:
  - EVENT_WRITE partial flushes (CS_PARTIAL_FLUSH, PS/VS_PARTIAL_FLUSH) and cache events;
  - EVENT_WRITE_EOP / EOS (CS_DONE) followed by WAIT_REG_MEM on their label;
  - ACQUIRE_MEM / SURFACE_SYNC (invalidate or write back the TC L1 / K$ / L2 / CB / DB caches for a range);
  - PFP_SYNC_ME.

  [doc: MJ Pettineo, "Breaking Down Barriers - Part 2: Synchronizing GPU Threads"
  (therealmjp.github.io/posts/breaking-down-barriers-part-2-synchronizing-gpu-threads/): without a flush, the next
  dispatch's threads fill idle cores while the previous one still runs, and a flush waits for all shader cores to go
  idle. The GCN packet names and their use for Vulkan barriers are from Mesa RADV (`si_cs_emit_cache_flush`,
  `RADV_CMD_FLAG_CS_PARTIAL_FLUSH`), from memory, **not re-fetched this session**.]
- Per-CU L1 and scalar caches are not coherent between dispatches. A consumer of another dispatch's writes needs a
  cache invalidate (ACQUIRE_MEM) as well as the wait [doc/inferred, same sources].
- The ASC rings are separate queues. Order between them and the graphics ring exists only through labels and
  RELEASE_MEM + WAIT_REG_MEM or MEM_SEMAPHORE [code liverpool.cpp:2276-2321; doc as above].

### 2.2 What the game emits (measured so far)

- Deck, early game, `GOW3_FRAME_STATS` gate 2 [log plan-linux-deck.md:819-823, run 7], per frame:
  - EOP: ~36 of type 4 (CACHE_FLUSH_TS), 2 of type 20 (CACHE_FLUSH_AND_INV_TS), 62 of type 40 (BOTTOM_OF_PIPE_TS);
  - EOS: 8 (CS_DONE 47);
  - EVENT_WRITE: 5 of type 44 (FLUSH_AND_INV_DB_META) and 15 of type 46 (FLUSH_AND_INV_CB_META);
  - compute RELEASE_MEM: 2;
  - ACQUIRE_MEM: ~150.

  **No CS_PARTIAL_FLUSH (type 7) was counted.** The type names come from GCN's VGT_EVENT_TYPE numbering [doc: AMD
  register headers, from memory]. Not measured at the graveyard spot on PC, and the counters do not say where these
  packets sit relative to dispatches.
- [inferred] Gnm's usual "wait for compute" is EOS CS_DONE plus WAIT_REG_MEM. So the game asked for at most ~8
  compute completions a frame in that scene, against our 37 drains in dispatch ranges.

### 2.3 What the port turns into dependencies

- The game's EVENT_WRITE, ACQUIRE_MEM and PFP_SYNC_ME packets are decoded and dropped. The graphics ring's
  EVENT_WRITE only drives occlusion queries [code liverpool.cpp:1692-1734]; ACQUIRE_MEM is a no-op [code :1839-1847].
  WAIT_REG_MEM waits on the CPU side for labels [code :1859ff]. EOP / EOS / WRITE_DATA run in order on stage B
  (`RunInOrder`), so labels are written after the work they cover (invariant 4) [code :445-456, 527ff, 743ff].
- GPU sync comes **only** from our tracker (section 1.2): read-after-write, write-after-read and write-after-write
  on overlapping buffer ranges (reads rounded to 4 KiB) and per-image state, plus layout changes. In-stream order is
  kept: one queue, recorded in decode order [code].
- Net effect:
  - Compute to compute: the port barriers wherever the tracker sees a hazard, whether or not the game synchronised
    there. Image write-after-write is coarser than the game's own contract (per image, not per texel region).
  - Graphics to compute and back: NVIDIA serialises anyway [trace, 1.4]. Where GCN would have overlapped a
    graphics-ring dispatch with the draws around it, we cannot.

### 2.4 What UE4 4.21's PS4 RHI depends on (not public; inferred from this build)

- `r.PS4DoComputeAutoFlush`: "When enabled, does a GPU wait and cache flush before and after compute dispatch to
  emulate DX11" [code: eboot string]. So by default **the PS4 RHI does not flush around dispatches**; it relies on
  explicit resource transitions [inferred]. In the public 4.21 RHI those are `RHITransitionResources` with
  Gfx-to-Compute, Compute-to-Gfx and Compute-to-Compute pipelines, and `EResourceTransitionAccess::ERWNoBarrier`
  ("UAV overlap"); how GnmRHI encodes them in PM4 is not known [inferred]. The cvar's default in this build is not
  checked (it would be in the cvar registration near the `r.PS4*` block, study-eop-wait-site.md section 1.1).
- `r.PS4StallsOnMarkers` adds stalls around markers (profiling only); `r.PS4.AsyncComputeBudgetMode` (CU masking /
  wave limiting); `r.AmbientOcclusion.AsyncComputeBudget`; `AsyncSSAOFence` / `Composition_ProcessAsyncSSAO`;
  `r.CompositionGraphOrder` ("... cluster up compute shaders for performance and control AsyncCompute")
  [code: eboot strings]. So the build has an async-compute SSAO path and an async translucency volume clear. Only
  the clear shows up as ASC work in the graveyard frame [trace].
- [inferred] What the game counts on: (1) dispatches it did not separate with a sync may run at the same time as each
  other and as the draws around them (GCN). (2) Where it did transition, the consumer sees the producer's writes.
  (3) ASC work is ordered against the graphics ring only through its compute fences (labels). The port meets all
  three conservatively: one queue, stream order, plus tracker barriers.

## 3. Options

### (a) Move independent graphics-ring dispatches to a Vulkan compute queue (semaphores)

- **What it buys.** Real overlap: the GCN behaviour the game was written for. On NVIDIA it is the only option that
  turns serialised, low-occupancy compute into overlap.
- **Ceiling** [inferred from 1.4, base clock]: duration x (1 - SM throughput) of the candidate dispatches. Light-grid
  injection ~0.13 ms at 4 % SM; volumetric fog light scattering ~0.15 ms at 30 %; P1655 / P1530 ~0.06 and
  ~0.12 ms at 40-50 %; post dispatch ~0.08 ms at 9 %. Roughly 0.1-0.4 ms a frame at 2.2 GHz, less at the real
  ~2.8 GHz, and only if each can overlap enough independent graphics work.
- **Dependencies to prove, per candidate.**
  1. Its inputs are final before the overlap window and stay unwritten during it.
  2. No graphics work in the window reads or writes its outputs.
  3. Write-after-read against the previous frame's readers of the same buffers or images.
  4. Its first consumer is far enough away to cover its run time.
  - Light grid looks best [trace RenderDoc B]. Inputs: constants and CPU light data. Outputs: arena buffers
    (1479 @ 250609664, 1,044,480 B and @ 511705088, 8,355,840 B), first read by volumetric fog light scattering
    after the prepass, HZB and all shadow depths. Buffers only, no images.
- **What it costs in code.**
  - A second command buffer and pool recorded by the stage B thread (invariant 2), or a second recorder.
  - A timeline semaphore that the graphics submission waits on before the first consumer. That needs a mid-frame
    submit split on the graphics queue, or a wait-before-signal timeline submit.
  - The compute queue must also wait for the previous frame's last reader.
  - The stream buffer, constant ring and every image are EXCLUSIVE to the graphics family [code 1.1]. They need
    CONCURRENT sharing, ownership transfers, or a separate compute-side ring. Arena buffers are already CONCURRENT
    with the compute family [code buffer.cpp:133-140].
  - Ring reuse and staging recycling must wait on the compute timeline (ring-reuse card: "compute queue never closes
    an epoch").
  - The barrier tracker must learn about cross-queue writes, otherwise later graphics-side barriers are dropped or
    wrong.
  - The readback queue (D3) should not be shared with this work.
- **Risk: high.**
  - Labels: EOP / EOS / WRITE_DATA written by the graphics side must not get ahead of compute work they cover
    (invariant 4).
  - Readbacks of compute-written ranges must wait on the compute timeline.
  - Mid-frame submits were measured before as +1.2 % mean, lows unchanged
    ([frame-cost-dropped-ideas](../patches/stage-b/frame-cost-dropped-ideas.md)). Not harmful, but each submit
    boundary also stops compute overlapping across command buffers [doc: NVIDIA "Vulkan Dos and Don'ts",
    developer.nvidia.com/blog/vulkan-dos-donts: "compute work from one command buffer can't overlap with compute work
    in subsequent command buffers"].
  - Pre-Ampere NVIDIA advice against overlapping graphics-queue compute with async compute does not apply to the
    4090 (Ada) [doc, same page].
  - The Deck (RADV) would gain GCN-like overlap too, but every rule has to hold there as well.
- **ASC dispatches** are the natural first users of a compute queue: the game already treats them as async and
  fences them. But it is one cheap dispatch a frame (0.013 ms), with four exclusive 3D images, so the value is low.

### (b) Defer or batch dispatches in the command buffer until the next dependent point

- **Mechanism.** Stage B would hold dispatch packets and record them at the first packet that touches what they
  write or read (tracker lookup), or at any ordering point: RunInOrder tasks (EOP / EOS / WRITE_DATA), WAIT_REG_MEM,
  DMA, copies, readbacks, flips, markers, a command-buffer cut. Hoisting earlier is impossible: stage A has not
  decoded the dispatch yet.
- **Gain on NVIDIA: small.** It merges runs, saving a few pass ends (4K target store / load) and switch waits of
  ~5-25k cycles each [trace rows 88, 802]. The deferred dispatches still run alone. The cost in 1.4 is that
  serialisation, not the switch count. Example: P1530 (run 6) needs depth and a clear just before it, so deferring
  it changes nothing.
- **Risk: medium to high.** `BindResources` reads guest memory and texture-cache state when the dispatch is
  recorded. Recording later binds later, after CPU writes, uploads or invalidations in between, unless everything
  is captured at the original point (constants already are, PostDraw). The hooks would see a different order:
  `upscaler->OnDispatch` (camera-motion trigger hash), `ObserveFrameMap` (U4 TAAU), V4's `NoteStencilPlaneWrites`,
  which must run before the next depth bind's `BeginRenderingFull` copy [code vk_rasterizer.cpp:3965-3990].
- **Verdict**: not first.

### (c) Reorder draws instead

Moving draws across a dispatch needs the same dependency proof in the other direction, on ~900 draws, with
stencil, occlusion queries and the frame map in play. Draws are not where the switch cost sits. Not proposed.

### (d) Cheaper ways to avoid the switch or drain cost

1. **Compute-to-compute write-after-write barriers the game did not ask for** (run 2, and any other run). Skip the
   image barrier when, together:
   - the image's last access was a compute write by the previous dispatch of the same run;
   - the new dispatch is compute with the same layout (`eGeneral`);
   - no guest compute sync arrived between the two: EVENT_WRITE CS_PARTIAL_FLUSH or a cache flush, EOS CS_DONE,
     EOP, WAIT_REG_MEM, ACQUIRE_MEM.

   This mirrors GCN, where those two dispatches overlapped. Effect: up to 15 of 37 dispatch drains a frame; time
   ceiling ~0.1 ms at the base clock (the run's 0.115 ms range minus 24 overlapped one-group dispatches)
   [trace/inferred]. The later reader still gets one barrier covering all the writes (stage-scoped execution
   dependency), so the HZB test is unaffected [code image.cpp:717-745; inferred].
2. **The stencil-plane clear** (runs 0 and 5: P1437 at 32640 groups writes 8 MB, then V4's `CopyBufferToStencil`).
   Recognise it in `BindResources`, like `IsComputeImageClear`, and record `vkCmdClearDepthStencilImage` on the
   stencil aspect: a uniform fill is V4's own invariant. That removes the dispatch, the 8 MB buffer write and the
   copy (0.17 ms of copy plus 0.13 ms of waiting a frame, plan-gpu-profiling.md). This is the plan's existing
   "stencil plane uploads" item and probably larger than anything here. Keep V4's rules: plane-sized and starting
   at the plane, single-sample, not reduced targets; a non-uniform stencil write still needs the copy.
3. **The ~6 small buffer clears (P1437)** could become `vkCmdFillBuffer` through the same recogniser. They already
   pipeline (no barrier between them) [trace rows 249-251], so the gain is CPU and descriptor work, not drains. Low.
4. **Cvars in this build** [code: eboot strings], all untested:
   - `r.PS4DoComputeAutoFlush` must stay 0 / default: 1 would add guest flushes around every dispatch.
   - `r.EnableAsyncComputeTranslucencyLightingVolumeClear` (one 0.013 ms dispatch; 0 would turn it into a graphics
     clear; no gain expected).
   - `r.Forward.LightGridPixelSize` / `r.Forward.LightGridSizeZ`: fewer cells make the 4 %-SM injection shorter, a
     quality trade for translucency, forward lighting and fog.
   - `r.VolumetricFog.GridPixelSize` / `GridSizeZ`: already set by the device profile (study-fog.md).
   - `r.HZBOcclusion=0` would remove runs 2 and 3, but the hzb-remap design needs it on (card hzb-remap).
   - `r.CompositionGraphOrder`: post-process order; effect unknown.

   None removes NVIDIA's serialisation.
5. **The NVIDIA drain itself.** No documented way exists to overlap a graphics-queue dispatch with draws in one
   Vulkan queue. NVIDIA's guidance is to minimise barriers and use an async compute queue [doc: NVIDIA "Vulkan Dos
   and Don'ts"; "Advanced API Performance: Barriers", developer.nvidia.com/blog/advanced-api-performance-barriers:
   redundant barriers and their wait-for-idle are "a major performance problem"]. **Not confirmed**: whether Ada's
   driver ever overlaps a dispatch with draws in the same queue. The trace shows no overlap (ps = 0 in every
   expensive dispatch range). Narrower barrier stage masks were measured before as -0.8 % GPU active, not a win on
   NVIDIA ([frame-cost-dropped-ideas](../patches/stage-b/frame-cost-dropped-ideas.md)). Do not re-propose them.

### Which first, and how to measure the opportunity first

1. **Instrumentation (no behaviour change)**: `GOW3_DISPATCH_DEPS=1`, dev build only (compiled out of release,
   rule `GOW3_DEV_TOOLS`).
   - Stage A: per graphics ring, a small "guest sync since the last dispatch / draw" mask. Bits: EVENT_WRITE by type
     (CS_PARTIAL_FLUSH, cache flush, DB/CB meta), EOS CS_DONE, EOP, WAIT_REG_MEM, ACQUIRE_MEM with its
     `cp_coher_cntl` bits, PFP_SYNC_ME. It goes into the dispatch's draw-pipe packet (PostDraw already carries CS
     registers). The mask after a dispatch is read at the next draw or dispatch.
   - Stage B, in `DispatchRecord`: why `needs_barrier` went true, classified per trigger:
     - buffer read-after-write / write-after-read / write-after-write, with the exact range, and whether the overlap
       exists only because reads are rounded to 4 KiB (keep the unrounded ranges in a side list while on);
     - image layout change / RAW / WAR / WAW, with image size and format;
     - which items in the flushed batch were passengers (pending image barriers or the global memory barrier) rather
       than the trigger.
   - Distance in draws to the **last producer** of each input (buffer range or image written by a draw, copy or
     dispatch) and to the **first consumer** of each output. Stage B already sees every access through the tracker
     and image state; record a per-frame sequence number on write.
   - Flags for hook involvement: HLE replaced, V4-marked, frame-map / TAAU, `upscaler->OnDispatch` trigger hash.
   - Output: one line per dispatch for one frame on the frame-capture trigger, and a 5 s summary by pipeline hash.
     Join with GPU Trace by run position and order: labels carry command addresses that change every frame, so match
     by position.
   - **The opportunity number**: dispatches with (i) no producer among the N draws before them and (ii) no consumer
     among the N draws after them (N = 1, 10, 100), split into buffer-only and image cases. Plus how many dispatch
     barriers are write-after-write only with no guest sync between, or exist only because of the 4 KiB rounding.
2. **First behaviour switch**: `GOW3_DISPATCH_OVERLAP=1`, (d)1 above, restart-only, default off (invariant 1).
3. Then, if 1 shows a buffer-only dispatch with a long consumer distance (expected: the light grid),
   `GOW3_ASYNC_LIGHT_GRID=1` as the first compute-queue experiment, scoped to the dispatches of that run by
   pipeline hash. A separate design doc first.

## 4. Things that must not break

| What | Why it is at risk | How a mistake would show |
|---|---|---|
| Stale reads / missing writes between dispatches | (d)1 skips a barrier that was a real overlap; (b) binds late; (a) misses a semaphore | Occlusion: objects popping out or in when the camera turns (bounds), flicker. Fog: banding, black or blown-out volumetric fog. Lighting: lights flickering on translucency. Varies frame to frame; may vanish under RenderDoc (captures serialise) |
| HZB occlusion (runs 2-3, readback copy, hzb-remap) | Bounds upload, HZB test, `CopyImageToBuffer` readback, and the remap serving the newest finished readback by PrimitiveId | Wrong culling: missing walls or props, pop-in, more draws (FPS drop) when everything is "visible". Check the hzb-remap log lines and `r.HZBOcclusion` state |
| V4 stencil plane | `NoteStencilPlaneWrites` marks a plane at bind time; the next depth bind copies it [code vk_rasterizer.cpp:2440, 3965-3990]. Deferring or moving the clear past that bind copies a stale plane | V1 returns: shadows drawn as a big dark box near Dan / torches (T-V4) |
| Frame map / motion vectors / DLSS (U4) | Hooks run at the dispatch's stream position [code :1791-1803]; DLSS replaces the TAAU dispatch and evaluates inline; camera motion triggers on a compute hash | DLSS ghosting or smearing, a wrong-frame jitter, black output. Never move or defer the TAAU dispatch or the trigger-hash dispatch |
| Early-frame EOP labels, guest fences (invariant 4) | Work on a second queue finishing after a graphics-queue label the game reads; ASC RELEASE_MEM labels | Guest heap corruption class (Bloodborne 2026-10-01): random crashes and memory growth, sometimes much later |
| Readbacks (D3 queue, write-fault downloads) | A download of a compute-written range must wait on whichever queue wrote it | Stale CPU reads: wrong particle counts, HZB results one frame older than expected |
| Draw pipe / stage A ordering | ASC dispatches enter the stream where the round-robin puts them; WAIT_REG_MEM on graphics waits on labels written by ASC packets on the CPU side | Deadlock (a graphics wait never met) or a guest wait met too early |
| Command-buffer cuts (invariant 3) | A second command buffer or a deferred dispatch crossing a cut needs pipeline, descriptors and push constants rebound | Validation errors, garbage dispatch output |
| Barrier tracker state | Skipped barriers must keep the image's write state, so the next reader still waits | A sampled read of a half-written image (HZB test) |
| The Deck | RADV really overlaps dispatches, unlike NVIDIA, so a wrongly skipped barrier is likelier to show there | Same symptoms, more often; test on both |

## Recommended first experiment

**Step 0 (no launch needed yet)**: build `GOW3_DISPATCH_DEPS` (dev build) as in section 3. The first run with the
user's go, at the graveyard spot with `-Dev -NoStats`, logs one frame on the capture trigger. That gives the
guest-sync mask between the 24 bounds dispatches, the trigger class of each dispatch barrier, and producer / consumer
distances. If the game puts a compute sync between the 24 dispatches, (d)1 is moot. Report it and move to the
stencil-clear item or the light-grid design.

**Step 1: `GOW3_DISPATCH_OVERLAP=1`** (restart-only env switch, dev and release, default off; launcher toggle only
if it wins).
- **Where.** In `BindTextures`' storage-image `Transit` (vk_rasterizer.cpp:3160-3170), pass a "compute overlap
  allowed" flag. `Image::GetBarriers` then treats General + compute ShaderWrite -> General + compute
  ShaderRead|Write as no barrier. Conditions:
  - the image's last writer was the immediately preceding dispatch (a per-image dispatch sequence number);
  - no draw, copy or other image transition came between;
  - stage A's guest-sync mask for this dispatch is empty.
- **State.** Keep the write state so the next reader still gets its barrier.
- **Out of scope.** Buffers keep the current rule in this step.

**A/B** (one change per launch, same spot and settings, `medievil.ini` backed up and diffed):
1. GPU Trace, `-Labels Host`, off vs on: drains in dispatch ranges (expect ~37 -> ~22 a frame), run 2's summed range
   time (0.115 ms -> expect ~0.02-0.05 ms at 2.2 GHz), total go-idle per frame, GPU frame time.
2. Release build, in-place exe swap, Nsight Systems light or PresentMon at the 237 cap: GPU active per frame and the
   1 % / 0.1 % lows. The expected gain (≤ ~0.07 ms at the real clock, ≤ ~2 %) is near noise, so judge by GPU Trace
   first.
3. Visual, the user: walk and pan through the graveyard and a crypt, watching for occlusion pops (walls, props,
   gravestones blinking out) and frame-to-frame differences. The HZB test reads these bounds.
4. Deck (RADV) afterwards: same check, since a real overlap happens there.

What each outcome means:
- Fewer drains, no time gain: tiny overlapping dispatches are FE-bound, and the barrier route is exhausted for
  compute. Go to the stencil-clear replacement, then the light-grid queue.
- Time gain without visual change: keep it, and look at whether the same guest-sync rule extends to buffers.
- Any pop: revert; the regions overlap and the game relies on ordering we cannot see.
