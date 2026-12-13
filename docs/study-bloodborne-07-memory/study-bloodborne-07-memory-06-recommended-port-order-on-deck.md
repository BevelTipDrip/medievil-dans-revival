Part of [study-bloodborne-07-memory](../study-bloodborne-07-memory.md) · section 06

## 5. Recommended port order on `deck-lab`

One change per launch, each with the user's go; every step behind a switch, the earlier ones kept switchable.

| Step | Change | Read / port first | Deck test | Pass |
|---|---|---|---|---|
| 0 | **Probes, no game** (U5-0 extended): `VK_AMD_buffer_marker` on RADV; marker visibility to a polling CPU; GPU write bandwidth into type 5; **0.7's `DmaBufWorks`** (offset mapping, CPU read speed through the driver's mapping); 256 MiB chunk allocation time; GTT growth to 6 GiB via `drm-memory-gtt`; `vkQueueBindSparse` 1k / 10k | `_probes.cpp:347-457`, `_chunks.cpp:9-95`, `tools/sparse_host_probe.c` | probe output | as design U5-0, plus CPU reads ≥ 1 GB/s |
| 1 | **Gate 2 run** (stats in `3efee7a`) + two counters: CE packets (`DumpConstRam` count / bytes) and Linux pool commit / decommit rate and sizes | — | one stats run, graveyard | lines print; tells whether item 11 matters and how hot the pool churn is |
| 2 | **L2 on Linux**: decommit keeps the view (VA keeps phys) | our `pool_decommit_impl`, Windows M1 | launch A/B | decommit ms down, no visual change |
| 3 | **GPU-ordered fences under the copy model**: signal thread (EOP, EOS, WRITE_DATA, RELEASE_MEM), GPU idle and frames retired on it, WAIT_REG_MEM flush, batching, pacing `decode` K=2 with a MediEvil leak watchdog; toggle at a GPU-idle boundary | `raster_signals.cpp`, `command_processor.cpp:203-261`, `:505-623`, `gnm_driver.cpp:84-196`, `:538-567`, `cp_graphics.cpp:739-827` | live A/B 20 s a side + 30 min soak | design's U5-2 rule (ΔFPS ≥ −2%, lows not worse, no heap growth / crash) |
| 4 | **Chunk memory** (U5-3): `gow3_guest_memory.cpp` + runtime chunk plumbing, lazy grid cells at first pool commit, `memset` on release; copy model otherwise | `bbport_guest_memory*.cpp`, `runtime_memory.c:146-221`, `backing.c`, `heap_commit.c:10-69` | launch A/B, 30 min, `Memory:` GTT line | boots, GTT within budget, faults/s unchanged, game-thread time not worse |
| 5 | **EOP labels by buffer marker + WRITE_DATA on the GPU** into chunks (U5-4) | `WriteLabelOnGpu`, `WriteDataOnGpu`, `cp_tasks.cpp:127-154` | live toggle | fence lag down, FPS ≥ step 3 |
| 6 | **Read-only buffers > 16 KiB in place** in the arena (integrated: all chunked blocks); guards (#10) bypassed there; DMA / fills in stream order over in-place ranges | `buffer_residency.cpp:619-668`, `raster_memory.cpp` | live toggle; the user watches for corruption | faults down by their share; no visual change |
| 7 | **GPU-written buffers in place**; D2 / D3 / twins / N-13 off for them; stage A reads wait on write ticks | `layer_bind.cpp:398-412` (logic), `raster_pipe.cpp:102-110`, `:336-342` | live toggle | downloads / twins 0; no visual change |
| 8 | **Const-RAM / ring write-after-read waits** (only if step 1 shows CE dumps or ring writes over in-place ranges) | `raster_pipe.cpp:155-300`, `buffer_cache.h:172-179` | live toggle, long run | no flicker; GPU waits ms/s small |
| 9 | **Texture sources from chunks**, image traps with one owner, synchronous eviction write-back | `buffer_cache.cpp:650-686`, `gpu_traps.c:79-...` | launch A/B | image upload CPU ~0; HZB / torches right |
| 10 | Footprint and threads (U5-10), huge-page advice on memfd views | — | launch A/B | same FPS, GTT down |
| 11 | Experiment: constants in place vs ring dedup | `memory_model.cpp:27-30`, `raster_pipe.cpp:351-400` | live toggle | keep only if stage B gains and GPU time < +3% |
| later | Layer module, only if sparse binds show in the Deck's frame costs | `gpu/layer/bblayer_gpu_memory.*`, `layer_paged.cpp` | — | — |

**Read first, in this order:**
1. `gpu/render/raster_signals.cpp` (whole);
2. `gpu/cp/command_processor.cpp:203-261` and `:505-623`;
3. `gpu/platform/gnm/gnm_driver.cpp:1-196` and `:538-567`;
4. `gpu/shim/bbport_guest_memory.cpp` and `_chunks.cpp`;
5. `src/runtime_memory.c:140-243` and `src/runtime_memory/backing.c`;
6. `gpu/render/raster_memory.cpp`;
7. `gpu/render/raster_pipe.cpp:100-345`.

All of these are at `0fc2921`. Cite `0fc2921` in each port's commit message (START-HERE rule).
