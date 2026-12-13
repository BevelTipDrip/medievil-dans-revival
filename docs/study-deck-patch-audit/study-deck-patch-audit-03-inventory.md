Part of [study-deck-patch-audit](../study-deck-patch-audit.md) · section 03

## 1. Inventory

Sources swept: both toggle words (`gpu/shim/gow3_toggles.h:25-124`, the comment at `src/runtime_memory.c:1440-1464`);
every `GOW3_*` read in `src/`, `gpu/shim/`, `gpu/shadps4/`, `run.py`, `scripts/`, `launcher/` (~230 names, of which the
performance ones are below; diagnostics, cheats, input, upscaler and TAA switches are left out); `patches/MediEvil.xml`;
`scripts/ue4_override.py` and `scripts/graphics_options.py` (`PERF_SWITCHES`, `PRESENT_DEFAULTS`, the presets);
fix-inventory.md (`lab` to `8187eb0`); `git log lab..deck-lab` (60 commits) and `8187eb0..lab` (docs and UI only).

Columns: default **PC** / **Deck** (Linux, 8 threads, integrated GPU; "user" = the user's Deck ini or extra-env).
Switch: `w1:N` / `w2:N` = toggle file first / second word, value N (a set bit switches the item **off**), `env`,
`ini`, `xml` (eboot patch), `build`. PC gain: the docs' own number, [measured] in the cited doc. "Deck?":
**A/B** = switched on the Deck; **rate** = only its hit rate or counter seen in a Deck log; **no** = nothing.

### 1.1 Draw pipeline and helper threads (inherited lineage: `docs/parallel_gpu.md`, measured on the base port's game, not MediEvil)

| # | Patch | What | Thread / resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 1 | Two-stage draw pipe (+ pipelined tasks, pending fence waits, dispatches, memory writes, indirect draws) | stage A decodes PM4, stage B (`gow3:DrawRec`) records draws | +1 thread that spins 50 us then sleeps | on (>= 8 threads) / on | w1: bits 37-42, 46; `GOW3_DRAW_PIPE` | +19% (16 thr), **+18% at 4c/8t taskset**, +32% whole pipe | no (always on) |
| 2 | Vulkan recorder thread | `vkCmd*` replayed on `gow3:VkRecorder` from 32 KiB chunks | +1 thread, 63% of a CPU on the Deck | on / on | w1:16; `GOW3_VK_RECORD_THREAD` | 103.5 vs 94.9 FPS (fences by recorder step) | rate (63%) |
| 3 | Draw preparation (pipelines, sharps, vertex inputs) | scanner + workers prepare draws ahead of stage A / B | 4 SCHED_IDLE workers + scanner, ~0.76 CPU on the Deck | on, workers = threads/2 (8) / 4 | w1:8192 (use), w1:4096 (sharps, vertex); `GOW3_PREP_WORKERS` | +11.5%, +3%, +5.5%; at 4c/8t +28% | rate (97.8% prepared) |
| 4 | Constant ring on stage A | small read-only buffers copied by stage A, stage B only binds | stage A memcpy; ring 96 MiB | on / on | w1:2^36; `GOW3_CONSTANT_RING_MB` | +11% | no |
| 5 | Recorder fences / E1 end-of-shader deferred | EOP / EOS labels written by the recorder after the host copies | recorder | on / on | w1:2^41; `GOW3_EOS_DEFERRED` | tasks 0.52 -> 0.23 us/packet (E1) | no |
| 6 | Copy threads: deferred uploads, deferred stream copies, parallel large copies | guest -> staging memcpy on copy threads, fences wait | 2 threads (normal prio) on the Deck | on / on | w1:256, w1:16384, w1:131072; `GOW3_COPY_THREADS` | streaming stalls 60-170 -> 40-50 ms | rate ("copy threads" blocked 0.4-2%) |
| 7 | Small host copies replayed by the recorder (default) vs copy threads | in command order on `gow3:VkRecorder` | recorder | recorder / recorder | w1:524288 = copy threads | rescore A2 | no |
| 8 | Async shader / pipeline compile | background compile, capture threads | 4 + 2 threads (6 + 2 PC) | on / on | `async_shaders`; `GOW3_ASYNC_SHADERS` | hitch removal | no |
| 9 | Driver memory calls off stage B | image frees on a worker, 32 MB residency chunks allocated ahead | 1-2 workers | on / on | `GOW3_IMAGE_RELEASE_THREAD`, `GOW3_RESIDENCY_CHUNK_MB` | NVIDIA lock waits 33 ms -> 0 | no |
| 10 | D3 downloads on a readback queue | per-page write ticks, copy on a compute-only queue | 2nd queue + semaphore | on / on | `GOW3_READBACK_QUEUE` | each download waits for its write only | rate (downloads ~0/s) |
| 11 | Texture binding helper (opt-in) | forks texture binds to a spinning helper | +1 spinning thread | off / off | `GOW3_TEXTURE_HELPER`, w1:2^34 | neutral (Bloodborne) | rate (0 binds) |

### 1.2 Stage B per-draw caches and memos

| # | Patch | What | Thread / resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 12 | Region cache | 8 entries per thread in front of `runtime_memory_clamp` | per-thread | on / on | w1:1 | (inherited) | no |
| 13 | Fetch shader cache | | stage A | on / on | w1:2 | (inherited) | no |
| 14 | Page tracking early exit | no range mask when nothing is CPU-modified | stage B | on / on | w1:4 | (inherited) | no |
| 15 | Pending-op poll limit | semaphore query 1 in 32 polls | stage B | on / on | w1:8 | (inherited; matters more where the query is an ioctl) | no |
| 16 | Image description cache (2-way, 4,096 x ~300 B) | | stage B, ~1.2 MB | on / on | w1:32 | 65.6 -> 93.9 FPS with #19 | no |
| 17 | Lock-free upload check | | stage B | on / on | w1:64 | (inherited) | no |
| 18 | FindImage cache (1,024) | | stage B | on / on | w1:128 | (inherited) | no |
| 19 | Texture binding memo, texture view memo | | stage B | on / on | w1:1024, w1:2^33 | 81.5 vs 80.8 FPS (view memo + #22) | no |
| 20 | Barrier tracker access memo | | stage B | on / on | w1:512 | (inherited) | no |
| 21 | Coarse (4 KiB) read tracking for barriers | wider read ranges: fewer inserts, may add barriers | stage B; GPU barriers | on / on | w1:2048 | (inherited) | no |
| 22 | Record-chunk write prefetch | `prefetchw` a few lines ahead in the record chunk | stage B | on / on | w1:2^32 | with #19 | no |
| 23 | Early draw inputs | vertex / index resolved inside BindResources | stage B | on / on | w1:2^35 | (inherited) | no |
| 24 | Render-state memo | reuse the open pass's state | stage B | on / on | w1:2^44 | +9% | rate (93.7% vs 81.5%) |
| 25 | Texture-set memo, region stamps, two-way slots, 32,768 slots (~52 MB) | a stage's resolved textures by prepared T# hashes | stage B; 52 MB table | on / on | w1:2^45; `perf_texture_memo` (`GOW3_TEXSET_REGIONS`, `GOW3_TEXSET_TWO_WAY`); size: build | +5.6%; stamps 83.6 -> 92.3% hits; slots 8,192 -> 32,768 +1.3% | rate (99.3% vs 92.1%) |
| 26 | UpdateImage lock-free fast path | | stage B | on / on | w1:2^30 | +2% | no |
| 27 | P1 dirty registers by word | | stage A / B | on / on | none | 114-123 -> 124-131 FPS (+8%) | no |
| 28 | Bulk descriptor copy per push | 3 `RecordData` instead of ~16 | stage B | on / on | w2:1; `perf_lean_binding` | -0.12 us/draw (N-30) | rate |
| 29 | Sampler handle memo | per-thread direct-mapped | stage B | on / on | w2:2; `perf_lean_binding` | -0.085 us/draw (N-31) | no |
| 30 | Stream-class table (65,536 x 16 B, 1 MB) | replaced an `unordered_map` cleared at 262k | stage B | on / on | none | hitch ObtainBuffer 10-12 -> 0.5 ms | no |
| 31 | S2 small read-only buffers from the arena | bind clean ranges in place, upload once | stage B; page protection | on (MediEvil) / on | `perf_small_buffers`; `GOW3_STREAM_CLEAN` | best lows then (T-S2b) | rate (59% vs 51%) |
| 32 | Constant-ring reuse | rebind the first copy of a range within a command buffer | stage A table (4,096); ring 96 MiB | on / on | w2:4; `perf_ring_reuse` | 1% / 0.1% lows +9 / +8 FPS; BAR writes -81% | rate (8.75 MB/frame reused) |
| 33 | HLE copy shader as one dispatch (+ 64 KiB merge distance) | | GPU compute | on / on | w1:2^43; `GOW3_COPY_MERGE_KB` | GPU 2.1 -> 0.6 ms (base port's game) | no (likely unused by MediEvil) |
| 34 | ThinLTO | | build | on / on | `GOW3_LTO` | per draw -4-7% median, mean +3% (noise) | no |
| 35 | **C1** semaphore poll interval | end-of-pipe retirement queries the tick at most every 100 us | stage B ioctl | on / on | w2:16; `GOW3_SEMAPHORE_POLL_US` | Deck-designed | **no** (built `f03ee52`) |
| 36 | **Recorder lean mode** | no recorder spin; polled labels do not wake it | recorder, stage B futex | off (> 8 thr) / on | w2:32; `GOW3_RECORDER_LEAN`, `_WAKE_US`, `_HANDOFF_KB` | Deck-designed | **no** |
| 37 | **C5** readback pre-check | seqlock spans skip `readback_mutex` | stage B | on / on | w2:128 | Deck-designed | **no** |
| 38 | **#6** cache-line groups | `alignas(64)` for cross-thread fields | all GPU threads | on / on | build `GOW3_CACHELINE_PADDING` | Deck-designed | **no** |
| 39 | **Static GPU library + D1 initial-exec TLS** (Linux) | no PLT / `__tls_get_addr` | build | n/a / on | build `GOW3_STATIC_GPU` | Deck-designed | **no** |
| 40 | **#4** stage B bounded spin (opt-in) | spin up to 200 us before blocking | stage B, power | off / off | `GOW3_STAGE_B_SPIN`; w2:1024 | Deck-designed | no |
| 41 | x86-64-v3 build flavour (opt-in) | | build | off / off | `GOW3_CPU_LEVEL=v3` | Deck-designed | no |

### 1.3 Barriers, sync and readbacks

| # | Patch | What | Thread / resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 42 | **Fewer render pass breaks** (a) read-after-read, (b) depth sampled in place in `DepthReadOnlyStencilAttachment`, (c) stencil rebind | | stage B; GPU (driver drains) | on / on | `perf_lean_barriers` (`GOW3_SKIP_READ_BARRIERS`, `GOW3_DEPTH_SAMPLE_IN_PLACE`) | fight lows 107.6 / 100.5 -> 119.7 / 117.4 | no |
| 43 | Narrow image stages | transitions wait for the reading stages | GPU | on / on | w1:2^31 (Linux: this only); `GOW3_NARROW_IMAGE_STAGES` | GPU active -0.8% (N-16) | no |
| 44 | Depth writes only with the depth test | | GPU layouts | on / on | `GOW3_DEPTH_WRITE_EFFECTIVE` | none (correctness) | no |
| 45 | W2 targeted end-of-pipe wait | wait only for copies reading the readback ranges | stage B; `host_copy_sources_mutex` per range | on / on | w1:2^60; `GOW3_EOP_TARGETED` | the full wait was ~21% of stage B | no |
| 46 | B1 targeted WRITE_DATA waits | 64 KiB-granule source table | stage B | on / on | w1:2^62 | 1 of ~120 waits skipped | no |
| 47 | Ordered guest writes (WRITE_DATA waits for deferred signals) | correctness wait | stage B | on / on | w1:2^49 | (correctness) | no |
| 48 | R1 readback submitted when recorded | | stage B | on / on | `GOW3_READBACK_SUBMIT` | none measured | no |
| 49 | Deferred image readbacks (64 copies) + stale readbacks | CPU reads the previous finished copy, no wait | stage B; per-event retirement | on / on (user) | ini `deferred_readback`, `stale_readback` | (pacing) | the user, Proton run 3: "seemed to help a lot" (mixed) |
| 50 | L5 drain before every queued command | | stage A | on / on | none | correctness (~37 drains/s) | no |
| 51 | Upstream `SyncWithDrawRecorder` / RecordData waits first | | stage A / B | on / on | `GOW3_RECORD_DATA_FIX` | correctness | no |
| 52 | Upstream barrier bundle: merged barrier ranges (gap 64), <= 128 image barriers per call, layer merge (opt-in) | | stage B; GPU | on / on (merge off) | `GOW3_TRACKER_MERGE_GAP`, `GOW3_BARRIER_MERGE` | hitch work (4 cores: worst 31 -> 18 ms, upstream) | no |

### 1.4 Guest memory sync, uploads, faults

| # | Patch | What | Thread / resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 53 | D2 + D2b precise CPU writes | bitmap check in every guest `memcpy` / `memset` / `memmove`; hits go to the GPU side | game threads; 32 MB sparse bitmap | on / on | w1:2^63; `GOW3_PRECISE_WRITE_RELEASE` | downloads 27/s -> 0; stddev 1.1-1.5 -> 0.3-0.5 ms | rate (0-3.8/s) |
| 54 | GPU write twins (16 KiB) | | fault path | on / on | `GOW3_GPU_WRITE_TWINS(_MAX)` | light-view stddev 0.56 -> 0.06 ms | rate (2 entries) |
| 55 | N-13 write fault without unrelated waits | | fault path | on / on | `GOW3_FAULT_PAGE_DOWNLOAD` | 127-158 -> 0.1-0.6 ms/s of waits | rate (0) |
| 56 | Fault window (256 KiB unprotected around a write fault) | fewer faults, more pages marked for upload | game threads; stage B uploads | on / on | w1:65536; `GOW3_FAULT_WINDOW` | +22% (base port) | rate (~1 real fault a frame) |
| 57 | C3 undefined targets after an unmap | | stage B; uploads | on / on | w1:2^61 | spikes 19 -> 7-12 ms | no |
| 58 | N-11 new images undefined | | uploads | on / on | `GOW3_NEW_IMAGES_UNDEFINED` | 4K target uploads gone | no |
| 59 | N-24 park targets an unmap frees (<= 768 MiB) | | memory | on / on | `GOW3_PARK_UNMAPPED` | "big spikes gone" (user) | no |
| 60 | V3 volumes through 2D array views | | GPU; uploads | on / on | w1:2^58; `GOW3_VOLUME_VIEWS` | lows ~60 -> ~100 | no |
| 61 | V4 stencil plane writes | | GPU copy | on / on | w1:2^59 | (correctness) | no |
| 62 | D1 unmap discard | | | on / on | w1:2^56 | never fires | no |
| 63 | HZB small mips rendered (N-22) | | GPU; culling | on / on | `GOW3_MICRO_MIP_TARGETS` | lows "significantly higher" | no |
| 64 | **U2** direct arena writes | arena in `DEVICE_LOCAL\|HOST_VISIBLE`; use ticks noted per `ObtainBuffer` | stage B; arena memory type | off / **on (Linux iGPU)**, user runs 0 | `GOW3_ARENA_HOST_VISIBLE` (start), w2:8 (direct writes only) | Deck-designed | **A/B: 62-63 FPS both ways** [deck-u2-ab-1] |
| 65 | Hot pages (rejected), userfaultfd (rejected) | | | off / off | `GOW3_HOT_PAGES`, w1:32768; `GOW3_UFFD` | 33 FPS / no change | uffd: **A/B worse** (69.0 -> 62.4) |
| 66 | Async fences (rejected for the guest) | | | off / off | `GOW3_ASYNC_FENCES`, w1:262144 | 79 vs 83 (not MediEvil) | no |

### 1.5 Runtime (HLE, guest memory)

| # | Patch | What | Thread / resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 67 | R2 + R3 rwlock hash set, pool free-page hint | | game threads | on / on | none | +17% median FPS | no |
| 68 | Lock-free region reads + L2 bucket caches | seqlock reads; spin up to 400k TSC cycles through an edit | stage A / B | on / on | `perf_lockfree_memory` (`GOW3_OPTIMISTIC_CLAMP` live, `GOW3_REGION_BUCKETS` restart) | stage A 13.4 -> 7.1% in CollectRingBindings; "best it's been" | no |
| 69 | M1 / M1b kept pool views, decommit keeps access | | | **Windows only** / n/a | w1:2^31 (Windows), `perf_cheap_frees` | trim episodes gone; decommits 320 -> 41 ms / 5 s | n/a |
| 70 | **D4** pool maps outside the table lock (Linux) | | game threads; mmap_lock | n/a / on | w2:256 | Deck-designed | **no** |
| 71 | **D5** table rwlock spin (1,000 pauses), empty hook flush | | all | n/a / on (spin); both (flush) | w2:512 | Deck-designed | **no** |
| 72 | **D2 (Deck)** cached `scePthreadGetthreadid` (Linux) | | game threads | n/a / on | none | Deck-designed | no |
| 73 | Deck opt-ins: pool prefill / populate, core-scheduling cookie, nice (`impl-deck-build-sched-pool.md`) | | | off / off | `GOW3_POOL_PREFILL_MB`, `GOW3_POOL_POPULATE`, `GOW3_STAGE_B_CORE_SCHED`, `GOW3_THREAD_NICE` | Deck-designed | no |
| 74 | Dedicated stage B core (rejected on PC) | | | off / off | `GOW3_STAGE_B_CORE` | slow frames unchanged | confounded (rescore A3) |

### 1.6 Presentation and pacing

| # | Patch | What | Thread / resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 75 | **Precise vblank tick at 960 Hz** | fixed grid; `sleep_until(slot - 700 us)` then a pause spin | vblank thread spins ~0.63-0.67 of a CPU; Windows: TIME_CRITICAL + MMCSS | **on** / on by default, **off in the user's ini** | ini `present_precise_tick`, `present_tick_hz`; `GOW3_PRECISE_TICK`, `GOW3_TICK_SPIN_US` | 1% lows 118-119 at a 120 cap (T-P120) | Proton run 4: off gave "completely flat 60" (user) |
| 76 | Present on the vblank thread | | vblank thread | on / on | ini `present_inline` | the two essential settings with #75 | no |
| 77 | Reflex limiter; **precise limiter + hold + present priority** as its fallback | AMD / Intel / RADV get the precise limiter: slot wait spins 700 us | vblank thread (Windows TIME_CRITICAL) | Reflex (NVIDIA) / precise fallback, limit 0 in the user's runs | ini `present_limiter`; `GOW3_PRECISE_LIMIT`, `GOW3_LIMIT_HOLD`, `GOW3_PRESENT_PRIORITY`, `GOW3_PACER_SPIN_US` | lows up to 118 at 120 | no |
| 78 | Auto frame limits for VRR | | | on / on | ini `fps_limit`, `display_vrr` | flicker gone | no |
| 79 | frames_queued 1 (default) | | stage B flip wait | 1 / 1 | ini, `GOW3_FRAMES_AHEAD` | 2 hurt the lows | no (rescore A1) |
| 80 | **E1 bundle** (opt-in env, used on the Deck): early frame EOP, decode pacing, OnSubmit on stage B, display-label fast path | | stage A -> stage B | off / user on | `GOW3_EARLY_FRAME_EOP`, `GOW3_DECODE_PACING(_LEAD)`, `GOW3_ONSUBMIT_STAGE_B`, `GOW3_VO_LABEL_DRAIN` | Deck-designed | **A/B**: D0-D2 and E1 (FPS 64-65 all) |
| 81 | Drain sleep, GPU-ordered fences (opt-in, rejected) | | | off / off | `GOW3_DRAIN_SLEEP`; `GOW3_GPU_FENCES` | n/a | **A/B**: 60.7 vs 64.0; 41.2 vs 64.0 |

### 1.7 MediEvil-specific (UE4 config, eboot patches, hooks)

| # | Patch | What | Resource | PC / Deck | Switch | PC gain | Deck? |
|---|---|---|---|---|---|---|---|
| 82 | HZB occlusion through the remap hook + buffered queries 3 | culls; readback copies every frame | GPU readbacks; game thread ~100 us a map (Deck); stage B retirement | on / on | `perf_hzb_occlusion`; `GOW3_HZB_REMAP` | 130 -> 160-178 FPS | **A/B**: "worse without it" (plan-linux-deck.md:1041-1042) |
| 83 | No forced depth prepass (`r.DBuffer=0`, `r.EarlyZPass=1`); occlusion queries off where the remap cannot run | ~600 / ~150 fewer draws | stage B, GPU | on / on | `perf_no_decal_prepass`; `GOW3_DECAL_PREPASS` | best lows then; +5% | no |
| 84 | Effects resolution 75 (separate translucency), fixed local / sun shadow sizes per preset, preshadows live (on), intro movie suspended, GPU particle bounds (xml, on), single particle pass (off), finer occlusion culling (xml, off, Deck), 512 MB framebuffer pool (xml, on: applied at 720p too) | | GPU; draws; memory | as listed | ini `effects_resolution`, `preshadows`, `perf_particle_single_pass`; xml | death effects 2.4-2.9 ms GPU -> <= 0.09; preshadows off ~130-150 draws; movie uploads 90 MiB/s -> 0 | no (finer HZB: planned) |
| 85 | **Forced 16x anisotropic filtering** | every trilinear sampler gets 16x | GPU texture bandwidth | on / on | `GOW3_FORCE_ANISO` (restart) | none measured (a quality choice) | no |

Rows grouped (#84 holds several small MediEvil items; #65, #66, #81 hold rejected ones). Counting each switchable item
once gives the 85 of the short answer; the remaining `GOW3_*` names are diagnostics, cheats, input, the upscaler / TAA
(off for MediEvil: `GOW3_UPSCALER=none`, so word-1 bits 20-29, 47-50, 51-55, 57 are inert here [code:
`run.py`; measured: "reduced-size draws 0/frame" in every Deck log]) or the Windows hitch bundle (timer resolution,
power throttling, futex condition variables: Windows-only paths [code: `src/compat_win.c:123-128`,
study-deck-other-threads.md 2.1]).
