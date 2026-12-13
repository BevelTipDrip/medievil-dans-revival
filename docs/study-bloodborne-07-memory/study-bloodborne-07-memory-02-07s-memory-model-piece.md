Part of [study-bloodborne-07-memory](../study-bloodborne-07-memory.md) · section 02

## 1. 0.7's memory model, piece by piece

### 1.1 Which way, per GPU class

`BbGuestMemory::MemoryModuleFits` turns the layer module on for every vendor (`gpu/shim/bbport_guest_memory.cpp:121-153`).
`Usable` picks how guest memory reaches Vulkan (`:173-285`). `Install` stops the game if none works (`:292-297`,
`gpu/buffers/memory_model.cpp:10-18`, exit 23).

| GPU class | Guest memory | Vulkan memory type | VRAM mirrors |
|---|---|---|---|
| AMD discrete, Linux (RADV) | Vulkan allocation exported as **dma-buf**, mapped by the runtime at the game's addresses (`AllocChunk`, `bbport_guest_memory_chunks.cpp:9-95`) | `HOST_VISIBLE\|HOST_CACHED`, not `DEVICE_LOCAL` (`FindType`, `bbport_guest_memory.cpp:66-85`); `eDeviceAddress` allocate flag for the module (`chunks.cpp:47-53`) | yes: known data (loader- or GPU-written) promoted to VRAM; GPU writes into VRAM only for blocks the CPU never touched |
| **Integrated / Steam Deck (RADV)** | same as AMD: dma-buf chunks | same (the Deck's type 5, `HOST_VISIBLE\|HOST_COHERENT\|HOST_CACHED`, gate 1) | **none**: `integrated_gpu` (`buffer_cache.cpp:62-63`, `:167`) makes `GarlicInVram()` false (`:119-125`). `BB_UNIFIED_MEMORY=1/0` overrides the device type (`docs/unified_memory.md:9-11`) |
| NVIDIA / Intel, Linux | **host import** (`VK_EXT_external_memory_host`) of the runtime's memfd backing view: the chunk stays in the memfd (`CHUNK_IMPORTED`, `AllocImported` `chunks.cpp:208-210`); dma-buf as fallback (NVIDIA's dma-buf maps at offset 0 only) | cached host type first, then any host-visible non-device-local (`FindHostType`, `chunks.cpp:126-140`) | yes |
| Windows, all vendors | host import of the section's view if the driver accepts it; else **private regions**: each direct allocation is `VirtualAlloc`ed memory placed at its guest address, its only view, imported (`bbport_guest_memory.cpp:225-243`, `src/runtime_memory.c:172-182`, `backing.c:219-254`). A second mapping of the same physical memory elsewhere stops the game (`backing.c:223-228`) | as above | yes |
| Diagnostics | `BB_GUEST_UNCACHED=1` (AMD device-uncached types, imitates NVIDIA), `BB_GUEST_VRAM` (ReBAR VRAM: 9-18 FPS, own CPU reads, `docs/SESSION_2026-10-24_25.ru.md`), `BB_GUEST_MEMORY=hostsim` | | |

**Lazy imports are off.** `BB_GUEST_LAZY` (udmabuf imports of the memfd per 32 MiB granule) has been off by default
since 2026-10-23: "buffers across its imports kept breaking: explosions, black surfaces, GPU faults"
(`bbport_guest_memory.cpp:191-195`).

### 1.2 How chunks map at guest addresses

Runtime: `src/runtime_memory.c` plus its parts in `src/runtime_memory/` (one translation unit).
- **Pool.** One memfd for direct + flexible memory, sealed so udmabuf could use it, with a `backing_base` second view
  (`backing.c:25-47`). It is advised `MADV_HUGEPAGE`: "4 KiB ones cost it 0.8 ms a frame on a Steam Deck (TLB)"
  (`backing.c:11-23`) [doc-c].
- **Chunk table.**
  - `chunk_fds` per 256 MiB grid cell (`runtime_memory.c:146-153`).
  - `whole_chunks` mode: one chunk per **direct allocation**, forced whenever the layer module is on (`Install`,
    `bbport_guest_memory.cpp:322-325`), because "a mapping then lies whole in one chunk buffer".
- **When chunks are made.**
  - Eagerly, at `sceKernelAllocateDirectMemory` (`kernel_api.c:8-55`: `import_chunks_unlocked` then `ensure_chunks`).
  - The Vulkan allocation is made with the runtime's write lock released: an import took 200-360 ms on a laptop, and
    every GPU query of the memory map waited for it (`backing.c:124-155`) [doc-m].
- **Mapping.** `map_phys` maps each guest mapping from the chunk's dma-buf fd at `phys − chunk.phys`, split where it
  crosses chunks; ranges without a chunk come from the memfd (`backing.c:256-300`). `add_region` maps the backing view
  from the same fd (`runtime_memory.c:207-221`), so every runtime write through `backing_base` lands in the chunk.
- **Release.**
  - Memory in a GPU chunk is cleared with `memset`, not punched (`zero_phys`, `backing.c:324-345`; `GPU_CHUNK`,
    `runtime_memory.c:153`).
  - Pinned memfd ranges are cleared too, under one mutex (`punch_or_clear`, `backing.c:302-322`). An import noted
    between a release's check and its punch kept old pages: "a label the guest waited for forever, 2026-10-23"
    (`runtime_memory.c:158-162`).
- **Heaps grow on demand** (`BB_HEAP_GROW`, default on).
  - Bloodborne's 2287 MiB GraphicsPrivate heap gets GPU memory for its first 512 MiB only (`kernel_api.c:39-45`,
    `runtime_memory_set_grow`).
  - A hook in the game's own range allocator (`gpu/games/bloodborne/hooks_heap.cpp`, header) carves the rest into
    320 MiB pieces with 64 KiB fences, "so every buffer the GPU binds lies whole in one Vulkan chunk" (`:195`). The
    next piece gets its chunk by `runtime_memory_commit`, which copies any touched memfd pages, maps the game's views
    onto the chunk and tells the GPU side (`heap_commit.c:70-167`).
  - Pieces are made ahead on their own thread: "a host memory import of 320 MiB took 120-170 ms" in the game's
    allocating thread (`heap_commit.c:10-69`) [doc-m].
  - Pieces free for 60 s are given back (`runtime_memory_decommit`, `heap_commit.c:204-281`), their Vulkan memory
    freed 3 s later (`RetiredChunks`, `bbport_guest_memory.cpp:330-363`).
  - Why: "about 1.5 GB of the PS4 heaps were allocated but never used" (`docs/CHANGES_0.7.md:48-50`).

### 1.3 How buffers are bound

- **Layer module** (`gpu/layer/bblayer_gpu_memory.h`, "independent of the shadPS4 code: plain Vulkan handles"):
  - sources are guest chunks (by physical address) and mirrors (by guest address);
  - `Resolve(va, size)` answers None / InPlace / Mirror / Mixed (`:45-56`). InPlace needs the range "whole in one guest
    source and physically contiguous" (`ResolveInPlace`, `:115-118`);
  - ranges of `WholeLimit` = 64 MiB and more go through a device-address page table in the translated shaders
    (`:76`, `layer_paged.cpp`; `Shader::paged_range_hook`).
- **ObtainBuffer** (`gpu/buffers/buffer_cache.cpp:391-598`). In layer mode, written bindings, bindings over 16 KiB,
  GPU-modified ranges and mirrored ranges go to `LayerBind` (`:459-470`, `gpu/layer/layer_bind.cpp:47-427`): the chunk
  buffer at `phys − chunk.phys`. Small read-only bindings (≤ `STREAM_THRESHOLD` 16 KiB, `buffer_cache.h:92`) are
  **still copied** into the stream buffer on a copy thread (`:537-570`). The reason (`:399-403`): "commands decoded
  later (WriteData, constant RAM dumps) change them on the CPU in decode order, and a draw decoded before must keep its
  values (buffer renaming)". `BB_CONSTANTS_IN_PLACE=1` binds them in place; it is off by default
  (`memory_model.cpp:27-30`).
- **Sparse arena** (`BB_LAYER_MEMORY=0`, AMD only). Still present: `BindInPlace` binds 16 KiB blocks of the arena to
  the chunk's `VkDeviceMemory` (`buffer_residency.cpp:619-668`, `MIN_BLOCK_SIZE` `buffer_cache.h:87`).
- **Why they left the arena** [doc-m]:
  - NVIDIA's `vkQueueBindSparse` held the GPU for 10 s or more (`bbport_guest_memory.cpp:130-134`);
  - on an RX 7800 XT the module was faster: Oedon Chapel 234 vs 213 FPS, a Yharnam route 4.30 vs 4.60 ms a frame
    (`docs/CHANGES_0.6.md:13-21`);
  - only the module was right without the game profile: a stale VRAM copy overwrote allocator bookkeeping, issue #119
    (`docs/CHANGES_after_0.5.md:178-188`). That is a mirror problem, so it cannot happen on the Deck.
- **No PS4 memory type in the policy.** VRAM eligibility is "every byte last written by a loader or by the GPU"; "Any
  memory type: what decides is that every write there is one we hear of" (`buffer_residency.cpp:608-616`). In 0.51
  `type == 3` (Garlic WC) still counted, but only with write tracking on
  (`3c57da4:.../buffer_cache.cpp:1947-1950`). In 0.7 the type is only reported to the game (`sceKernelGetDirectMemoryType`,
  `kernel_api.c:352`). WB Onion 0, WC Garlic 3 and WB Garlic 10 decide nothing on the GPU side.

### 1.4 What is still copied

| Data | 0.7 on the Deck | Ref |
|---|---|---|
| Vertex, index, structured, indirect, > 16 KiB constants | in place (chunk buffer) | `buffer_cache.cpp:459-470` |
| GPU-written buffers | in place | `layer_bind.cpp:398-412` |
| Small read-only buffers (≤ 16 KiB) | **copied** per binding into the stream buffer / constant ring (copy threads), with ring dedup (`BB_RING_DEDUP`, `raster_pipe.cpp:351-357`) | `buffer_cache.cpp:399-403`, `:537-570` |
| Texture sources | read in place by the GPU detiler (`ObtainBufferForImage` → `LayerBind`; `BB_CHUNK_TEXTURES`) | `buffer_cache.cpp:650-686`; `docs/unified_memory.md:20-22` |
| Textures, render targets | `VkImage`s (detiled, PS4 tiling); arena-bound sampling was "smeared and ghosted" (`BB_INPLACE_TEXTURES` off) | `buffer_cache.cpp:75-81`; `unified_memory.md:26-30` |
| GPU-written images the CPU needs | written back into guest memory (texture cache write-backs; on eviction synchronously) | `texture_cache_memory.cpp`; `docs/CHANGES_2026-10-03.md:32-36` |
| Staging | only for image uploads outside chunks and the non-chunk fallback | `buffer_cache.cpp:688-700` |

"host copies 0/frame" in the Deck line counts **waits** for host copies, not the copies themselves
(`frame_stats.cpp:427-439`, `blocked: ... host copies %.1f%% (%.0f/frame ...)`) [code]. The constant copies continue.

### 1.5 What write tracking remains

- **Runtime write watch.** A bitmap, one bit per 4 KiB page below 2^40 (`gpu_traps.c:36-78`). The writers the GPU
  side cannot see coming (libc imports, file reads, hooked game code) check the bits after writing and report
  (`runtime_memory_note_cpu_write`). File reads into GPU memory call `runtime_memory_note_write` first (`:16-35`). No
  page protection for this.
- **Write traps with one owner.** One reason byte per page (`trap_reasons`, `gpu_traps.c:79-101`): image traps
  (`BB_IMAGE_TRAPS`), the layer's mirror traps, and read traps (no access) for pages whose newest data is elsewhere.
  The texture cache and the layer trap the same pages, and "one's unprotect must not drop the other's trap". On the
  Deck only image traps fire, "on texture streaming, not every frame" (`unified_memory.md:28-30`).
- **`PageWatch` / `DirtyTracker`** (`gpu/memory/page_watch.h`, `dirty_tracker.h`): per 4 MiB region, CPU-modified
  and GPU-modified bits. Pages are watched by each image over them, and by the buffer tracker only while a CPU copy is
  clean (mirrors).
- **Diagnostics.** `BB_WRITE_VERIFY=1` protects watched pages to catch unannounced writes (`memory_model.cpp:22-25`).
  `fault_sites.cpp` maps faults to game functions "to replace page watching by explicit hooks".

### 1.6 Fences, labels, EOP, GPU idle, the submission lock

All in `gpu/render/raster_signals.cpp` unless noted.

| Guest-visible event | 0.7 | Ref |
|---|---|---|
| EOP, 32/64-bit data, **no interrupt** | `vkCmdWriteBufferMarkerAMD(BottomOfPipe)` into the chunk buffer, high half first; the target must be in a guest chunk (`GuestChunkSource`); occlusion results written before it; queued as a "signal after GPU" for WAIT_REG_MEM bookkeeping. Without the extension: end the render pass, barrier, `vkCmdUpdateBuffer` (portable path). Off on GFX8 (Polaris stall, #203) and with `BB_FREE_CHECK` | `WriteLabelOnGpu` `:255-324`; `cp/cp_tasks.cpp:127-154` |
| EOP with interrupt, other data, EOS, compute RELEASE_MEM | `SignalAfterGpu(fn, label, value)`: stage B holds them per tick (`local_signals`) until the end of the guest submission (`PublishSignals` `:18-50`). Then the `bb:GpuSignals` thread waits on the timeline semaphore and runs them in tick order (`GpuSignalLoop` `:407-479`) | `:52-78` |
| EOP timestamp | written by the GPU (`WriteTimestampOnGpu`) | `:243-253` |
| WRITE_DATA | `vkCmdUpdateBuffer` into the in-place target, also into a mirror holding it whole. Over 8 bytes it invalidates the texture at that address (FX history clears, "white after save"). Up to 8 bytes it is also a signal for WAIT_REG_MEM | `WriteDataOnGpu` `:142-174`; `buffer_cache.cpp:619-648` |
| GPU idle IRQ | `SignalAfterGpu(SignalGpuIdle(generation))` after the submission's last packet. It is idle only if nothing was submitted meanwhile (`generation`) | `cp/command_processor.cpp:521-573`, `:611-623` |
| Frame retired | `SignalAfterGpu(NoteFramesRetired(frame))` after a frame's last packet | `command_processor.cpp:575-609` |
| Submission lock (`BB_SUBMIT_LOCK`, default `decode`) | the lock releases when stage A has decoded everything (`ReleaseSubmissionLock`). A frame's first `BB_SUBMIT_AHEAD`=2 submissions go straight through; later ones, and `sceGnmSubmitDone`, wait until the GPU finished the previous frame (`WaitPreviousFrame`). "The game builds the next frame in the context of the frame before the previous one: Yahar'gul 1080p 101 → 154 FPS". Leak watchdog: +100,000 live game heap allocations, or any runtime heap growth, turns the overlap off for the session (counted in Bloodborne's libc, `BbHeapSites`) | `gpu/platform/gnm/gnm_driver.cpp:6-14`, `:84-196`, `:538-567` |
| WAIT_REG_MEM | a fence handed to the recording thread counts as written (`PendingFenceValue`). Else: drain the draw pipe while it is not idle, then **flush unsubmitted signals** and yield. Repaired command buffers or a recent corrupt EOP give up after 500 ms | `cp/cp_graphics.cpp:739-827` |
| Unsubmitted work | the signal thread waits in bounded 2 ms steps and asks for a flush every 50 ms while the tick is unsubmitted. The decoder flushes after 0.2 ms idle with signals pending (`BB_HONEST_IDLE_US`, `command_processor.cpp:241-261`) | `:420-452` |
| Submission batching | one flush per `BB_HONEST_FLUSH_US`=2000 us while the GPU has work. At once when the GPU is idle and less than 64 KiB of draws is queued, or when it is on its last submission (`BB_HONEST_DRAIN_FLUSH`). "A submission costs it ~65 us (heavy scenes: 13 a frame; 95 → 100 FPS with half as many)" | `SubmitForSignalsNow` `:346-394` |
| Device lost / hang | device lost reported from the wait; 10 s without progress: the watchdog says whether the GPU is stuck or the port's threads wait for each other (the Deck froze with audio playing before) | `:453-460`, `GpuWatchdog` `:481-507` |

**Ordering of GPU writes and CPU reads.**
- **The game's CPU reads** of GPU-written memory are ordered by the game's own fences, now GPU-ordered. Nothing is
  downloaded on the Deck: no mirrors, so no copy-backs.
- **Command-processor writes on the CPU over memory the GPU still reads in place** (write-after-read):
  - DMA fills and copies go to the GPU in stream order when the GPU "holds" the range (in place, GPU-modified or
    mirrored). On the CPU now, "it would land before earlier draws read the old data" (`gpu/render/raster_memory.cpp:6-9`,
    `:19-79`).
  - `DumpConstRam` (constant engine) writes on the CPU. It first waits:
    - for stage B to reach the last packet reading those bytes;
    - **for the GPU** only if stage B bound them in place (`gpu_reads`, filled by `BufferCache::in_place_read_hook`,
      `buffer_cache.h:172-179`, `rasterizer.h:863-866`; `WaitForPendingReads`/`WaitForInPlaceReads`,
      `raster_pipe.cpp:155-300`).
  - The regression this guards: "a dump while it is still queued on the GPU gave it the next draw's data ... Rare: ~1
    of 1000 dumps" (`raster_pipe.cpp:263-267`).
  - Ordered tasks that read guest memory count as recording-thread reads, not GPU reads. Before, "the frame's
    OnSubmit task made every later dump wait for the GPU: Deck 12 % of stage A" (`rasterizer.h:887-891`) [doc-m].
- **Stage A's own reads of GPU-written ranges.** GPU writes are noted by packet (`NotePendingGpuWrite`,
  `raster_pipe.cpp:102-110`). A small constant range with a pending GPU write is not copied but bound in place
  (`PendingWriteOverlaps`, `:336-342`, `:540-546`). Shader code the GPU copied is synchronised (`SyncProgramWrites`,
  `rasterizer.h:885`).

### 1.7 The guest heap corruption class, and how it was closed (mostly)

Symptom: guest fault at `0x263b8e7`, a free list head `0x0000005300000000`: something wrote into a block the game had
freed (`docs/parallel_gpu.md:549-563`).

| Cause found | Fix | Ref |
|---|---|---|
| GPU idle signalled at decode while deferred fences were pending | GPU idle only after the pipe drained and the labels are written (`work_retired`); now GPU-ordered (table above) | `docs/CHANGES_2026-10-02.md:84-91` [doc-m: 40 min clean] |
| Labels written with `memcpy`: two overlapping stores; the game freed the block between them ("frequent on Steam Deck") | one atomic store (`StoreLabel`) | `docs/CHANGES_2026-10-06.md:66-68` [doc-c: "not checked on the Deck"] |
| Evicted texture written back asynchronously after its pages were unprotected, over memory the game reused | synchronous write-back while protected | `docs/CHANGES_2026-10-03.md:32-36` |
| Images in a freed heap piece deleted only at the end of a batch; the game re-issued the address and the GPU drew there first | deletion before the first submission after the free (black blotches) | `docs/NIGHT_2026-10-25.ru.md:31-35` [doc-m: Deck 139 of 143 ranges late → 0] |
| Import noted between a release's check and its punch | pin mutex | `runtime_memory.c:158-162` |
| Diagnostics | `BB_FREE_CHECK` / `BB_POOL_WATCH`: every port write into guest memory checked against the label pool's free lists, GPU writes included (`bbport_free_check.h`) | |

**Still open:** issue #32, "rare guest fault at `0x263b8e7`" (`docs/CHANGES_0.7.md:155`).
- "Main open crash ... all reports on AMD, incl. Deck".
- Lead: the texture cache above its critical mark all session, 241-1032 evictions right before the crash.
- "Two-hour runs on the Deck did not catch it" (`docs/GitHub_review_2026-10-26.ru.md:89`).

### 1.8 Memory budget (GTT, pinned memory)

- **GTT double counting with lazy imports.** "The kernel counts every import whole in GTT, the same pages again in
  each: a Steam Deck run imported 6.9 GiB of a 4 GiB pool in 80 minutes, GTT reached 8.1 GiB and command submission
  failed (device lost)" (`bbport_guest_memory_lazy.cpp:205-210`) [doc-m]. A budget over the memfd size allowed 6.4 GiB
  (GTT 8.5 GiB) the next session (`:234-236`). Fix: overlap budget 1 GiB on ≤ 12 GiB GTT (`:211-233`), then lazy imports
  off altogether. This is specific to overlapping udmabuf imports; Vulkan-allocated chunks do not overlap.
- **Texture collector on integrated GPUs.**
  - Before: the budget was "all heaps minus 8 GB for the system" (~1 GB on the Deck), against GTT usage that holds
    ~4 GB of guest buffers. The collector evicted up to 40 images per submission (~66 a frame) and re-uploaded them
    (`docs/CHANGES_2026-10-03.md:22-31`) [doc-m].
  - Now the marks are 70 / 85 / 95% of the driver's current budget (`texture_cache_memory.cpp:171-180`). This port has
    it already (`texture_cache.cpp:1994`) [code].
- **Telemetry.** A `Memory:` line per stats window: the game's VRAM and GTT from `/proc/self/fdinfo` (`drm-memory-gtt`),
  RSS and the parts the port knows (`gpu/platform/videoout/frame_stats.cpp:57-125`).
- **Heap grow on demand** (1.2) and **smaller rings on cards with ≤ 3 GB** (not integrated: `buffer_cache.cpp:130-135`).
