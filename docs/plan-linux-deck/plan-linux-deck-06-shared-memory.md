Part of [plan-linux-deck](../plan-linux-deck.md) · section 06

## 5. Shared-memory (UMA) and handheld fixes

### 5.1 What UMA changes, and what it does not

On the Deck, "VRAM" is a carve-out of the same LPDDR5 as system memory. A GPU copy from staging into a device-local
buffer moves bytes within one DRAM, using ~2x the bytes of shared bandwidth (88 GB/s total, [inferred] typical
figure). There is no PCIe hop.

**What gets cheaper:**
- GPU reads of host memory. This is the cost that made Bloodborne keep hot data in VRAM and measure 48 vs 210 FPS
  on a discrete card (study-guest-memory-direct.md §1).
- CPU writes into device memory.

**What stays the same:**
- Every reason the port copies at all: tiled images, write tracking, and fences that signal before the GPU runs the
  work (study-guest-memory-direct.md §2, "the precondition").
- The CPU time of every memcpy. On the Deck the CPU, not memory bandwidth, is the scarce resource [inferred from
  #21: "CPU 58%, threads 50-70%" with low FPS].

Caveat [inferred]: on AMD APUs, GPU access to *cacheable* (snooped) system memory goes through the CPU's coherence
fabric and is slower than to the carve-out or to write-combined GTT. That is why U5 below needs a bandwidth probe
first.

### 5.2 Every copy or wait between guest memory and GPU memory [code]

| # | Site | What happens today | Memory type today (Deck: [inferred] which heap) | UMA / host-visible device memory changes |
|---|---|---|---|---|
| C1 | **Buffer uploads** `SynchronizeMemory` > `UploadCopies` (`buffer_cache/buffer_cache.cpp:1335-1386`, `:1388-1469`) | Dirty pages: guest > staging memcpy on the copy threads (`Gow3Copy::Async`, 1 MiB groups) or in the caller's batch (< 1 MiB); then `vkCmdCopyBuffer` staging > arena; submission and guest fences wait for the host copies (`Scheduler::WaitHostCopies`) | staging `HostUncached` (VMA prefer host, sequential write: write-combined GTT); arena = sparse, blocks from the first `eDeviceLocal` type (`:497-505`) | If arena blocks come from a DEVICE_LOCAL\|HOST_VISIBLE type and are mapped, the CPU can write guest bytes **straight into the arena**. No staging, no GPU copy, no render-pass end. Needs a guard: the GPU may still read the old bytes (U2) |
| C2 | **Precise CPU writes** `ProcessCpuWritesLocked` (`:1136-1185`, staging + copy at `:1156-1160`) | D2: guest libc writes into GPU-written pages queued as exact bytes, then staging + `CopyBuffer` before the next draw | as C1 | Same as C1: write into the mapped arena when the block's last GPU use is complete |
| C3 | **Small read-only buffers / constants** `ObtainBuffer` stream path (`:1026-1043`), constant ring (`renderer_vulkan/vk_constant_ring.h:32-42`) | CPU memcpy per bind into a ring the GPU reads directly; S2 binds clean ones from the arena | `Stream`: VMA prefer device + host access (`buffer_cache/buffer.cpp:34-63`): DEVICE_LOCAL\|HOST_VISIBLE when present. Stream 128 MiB, constant ring 96 MiB | **Already zero GPU-copy.** On the Deck the cost is footprint: 224 MiB of a possibly 1 GB carve-out (U1) |
| C4 | **Arena residency** `EnsureResident` (`:1262-1333`) | New 64 KiB blocks [inferred AMD sparse alignment] from 32 MB chunks allocated ahead (`ResidencyPool`); BDA page-table entries via staging + copy | `arena_memory_type_index` = first DEVICE_LOCAL type; BDA table `DeviceLocal` (`:508-511`), [inferred] ~128 MiB with 64 KiB blocks over 2^40 | Choose a type that is also HOST_VISIBLE and map chunks persistently (enables C1, C2, C5); the page table could be written by the CPU directly |
| C5 | **Buffer downloads** `DownloadMemory` (`:800-878`) | D3: wait for the newest write's submission, copy arena > `HostCached` staging on the readback queue (compute-only family, `vk_instance.cpp:517-528`), then memcpy into guest memory. Fallback: graphics-queue copy + `scheduler.Finish()` (`:859-864`) | `HostCached` staging (cached GTT) | With mapped arena chunks: wait for the tick, then memcpy **from the arena mapping** into guest memory. No GPU copy, no second queue, no semaphore |
| C6 | **Image uploads** `RefreshImage` (`texture_cache/texture_cache.cpp:1617-1734`) | guest > `HostUncached` staging (`ObtainBufferForImage`, `buffer_cache.cpp:1079-1111`, copy threads) > detile compute into `DeviceLocal` staging (`texture_cache/tile_manager.cpp:227-276`) > `CopyBufferToImage` | WC GTT, then device-local | Images still need detiling and an optimal layout. UMA saves nothing unless the detiler reads guest memory in place (U5). Gameplay uploads are ~0 after C3/N-11/the intro-movie fix (fix-inventory), so this mostly affects level loads |
| C7 | **Image readbacks** `ProcessDownloadImages` / `DownloadImageMemory` (`texture_cache.cpp:303-460`, `:489-520`); HZB, luminance, stale readbacks | image > `HostCached` staging copy, later memcpy into guest; `Finish()` on sync paths (`:370-376`, `:451`, `:518`) | cached GTT | Optimal-tiled images cannot be read in place: no change. The `Finish()` sync paths are the costly ones on any GPU |
| C8 | **Write tracking** `PageManager` (`page_manager.cpp`), runtime `runtime_memory_gpu_protect`, fault windows (`buffer_cache.cpp:555`) | `mprotect` + SIGSEGV (Linux default) or userfaultfd WP (`GOW3_UFFD=1`); 66k-200k pages/s unprotected on the 4090 machine (study-guest-memory-direct.md §3) | — | **UMA alone removes nothing**: tracking exists because the arena is a copy. Only U5 (GPU reads guest memory in place) removes it for in-place ranges |
| C9 | **Staging pool** (`renderer_vulkan/vk_staging_buffer_pool.cpp:23-31`, `:41-53`) | 16 MiB blocks, 512 MiB kept and pre-faulted (`GOW3_STAGING_KEEP_MB`) | WC GTT | Footprint: 512 MiB of 16 GB shared. Halve on the Deck (U1) |
| C10 | **Pool commit / decommit** (`src/runtime_memory.c:1055-1084`) | Linux: unmap + remap reserved per decommit (no keep-views) | — | Not UMA. Linux-specific CPU cost (L2) |

### 5.3 UMA fixes, ranked

The 4090 numbers (study-guest-memory-direct.md §3, study-frame-cost §1) are the only cost data so far. On the Deck the
same work happens at ~30-40 FPS on a CPU 2-3x slower per thread [inferred]. So per-frame costs that are small at
200 FPS matter more there. Every gain below is **[inferred] until measured on the Deck**.

| Rank | Fix | Expected gain on the Deck | Evidence | Effort | Risk | Low-end desktop too? |
|---|---|---|---|---|---|---|
| **U1** | **Heap audit and footprint.** Log the memory types and heaps at start, plus which heap each fixed allocation lands in: stream 128 MiB, constant ring 96 MiB, BDA table, residency chunks, staging keep 512 MiB. Size the fixed buffers by heap size on integrated GPUs: stream / ring 32-64 MiB if the device-local heap is ≤ 1 GB; staging keep 128-256 MiB (`GOW3_STAGING_KEEP_MB`, `GOW3_CONSTANT_RING_MB` exist). Test BIOS UMA 1 GB vs 4 GB once | Prevents the worst case. If the arena + images overflow a 1 GB device-local heap, the kernel evicts and refills buffers behind the driver: stutter, not a few %. The upside is avoiding a cliff, not a steady gain | Bloodborne's Deck GC bug (budget counted against the wrong heaps: constant evict/re-upload, `bloodborne_pc/docs/CHANGES_2026-10-03.md` "Steam Deck: запуск и сборщик текстур"); this port has that fix but not for its fixed buffers. 32 MiB constant ring ran full on the PC (N-14), so do not go below ~48 MiB without checking the "ring full" line | S (1-2 days) | L | iGPU laptops and handhelds on Windows too (Ally, 780M) |
| **U2** | **Direct arena writes.** Residency chunks from a DEVICE_LOCAL\|HOST_VISIBLE type when one exists, mapped persistently. C1 / C2 write guest bytes straight into the arena when the target blocks' last GPU-use tick is complete; otherwise the old staging path. Behind a toggle bit for A/B in one launch | Removes upload copies, their barriers, and the ~3 render-pass ends a frame they cause (study-guest-memory-direct.md §3: 2,388 per 5 s). On RADV every barrier is a cache flush / wait (cost per barrier [inferred] higher than NVIDIA). Also removes one memcpy hop (guest > staging > GPU copy becomes guest > arena). Plausibly a few % of frame time | 4090: uploads 380-585 MB/s, ~2-3 MB a frame; pass ends from uploads ~3/frame. The tick bookkeeping exists (`WriteTicks()` per 64 KiB page for D3, `buffer_cache.cpp:42`) | M (1-2 weeks) | M (data races if the guard is wrong: wrong vertices, flicker) | Desktops with ReBAR / SAM (the 4090 has a 23.6 GiB DEVICE_LOCAL\|HOST_VISIBLE heap): measure there too. Write-combined writes over PCIe cost about what staging writes cost |
| **U3** | **Downloads from the mapped arena** (C5) | Small in steady play (downloads 0/s after D2, fix-inventory); helps the fault and load spikes that still download | T-E1 "Buffer downloads/s" 0 | S once U2 maps chunks | L | ReBAR desktops (CPU reads of WC VRAM are slow, so probably not) |
| U4 | Write tracking A/B: `GOW3_UFFD=1` vs signals (C8) | Unknown. #30 saw no change on an 8-core desktop. On 4 cores the `mprotect` address-space lock and TLB shootdowns weigh more [inferred] | #30 perf: `mprotect` 7% of the draw-recording thread | none (one launch) | L | — |
| **U5** | **Guest memory as GPU-visible memory** (Bloodborne 0.5 AMD model: guest direct memory allocated as Vulkan host-visible *cached* memory, exported as dma-buf, mapped by the runtime at guest addresses, bound in place into the sparse arena; hot blocks rebound to device memory). On UMA the in-place read penalty mostly disappears, so fewer blocks need moving | The only structural change that removes uploads (C1, C6's CPU copy) and write tracking (C8) for in-place ranges. Potentially large on the Deck, but **only with GPU-ordered fences**: the guest rewrites per-frame data while the GPU still reads it (Bloodborne built a translated command processor for this; `GOW3_ASYNC_FENCES` here measured slower: the guest waits on fences) | study-guest-memory-direct.md §1-4; `bloodborne_pc/gpu/shim/bbport_guest_memory.cpp:46-65` (picks HOST_VISIBLE\|HOST_CACHED, not device-local), `:495-536`; RADV cannot import a memfd host pointer (§2) | L (weeks to months; Linux only, since Windows cannot alias Vulkan memory at guest addresses) | H | Linux AMD desktops; on discrete GPUs Bloodborne needed the VRAM rebinding |

**Gate for U5:** two standalone probes on the Deck, run before any design work. They are separate GPU programs, not
the game, but the user is told before they run.
- `bloodborne_pc/tools/sparse_host_probe.c`: can dma-buf-exported host memory back a sparse buffer, and how fast does
  the GPU read it compared with device-local memory?
- `bloodborne_pc/tools/host_import_probe.c`: confirms the memfd import failure on this Mesa.

If cached host memory reads at ≥ ~70% of carve-out speed, U5 is worth a design doc. Below that, U2 is the ceiling.

### 5.4 Linux and 4-core items (not UMA, likely bigger on the Deck)

| # | Item | Why | Where | Effort / risk |
|---|---|---|---|---|
| L1 | **Vblank tick = cap, no 960 Hz spin** | The default is a 960 Hz precise tick (launcher default `present_tick_hz=960`, `present_precise_tick=1`). Each tick spins 700 us of every 1.04 ms period (fix-inventory "Precise vblank tick"; `PreciseWait`), about 2/3 of one core. The Deck has 4 cores. Linux `sleep_until` is precise to ~50-100 us [inferred], so the spin can be short. Handheld preset: tick = cap (30 or 40), the rule found on PC (START-HERE "a cap holds when the tick is the cap") | `gpu/shadps4/core/libraries/videoout/driver.cpp:1083-1101`, `:1193-1205`; `launcher/medievil_launcher.py:343-346`; `scripts/graphics_options.py:265-273` | S / L |
| L2 | **Keep pool views across a decommit on Linux** (M1 + keep-access) | UE4 commits and decommits 64 KiB pool pages thousands of times a second (T-H1). On Linux each is `munmap` + `mmap` under the table lock (`pool_decommit_impl`). That takes the address-space lock for writing and sends TLB shootdown IPIs to all 8 threads. On Windows the fix cut decommit time 320 to 41 ms per 5 s. Linux version: the memfd mapping stays (physical pages unchanged), so a commit back at the same address is a table update only | `src/runtime_memory.c:999-1003`, `:1055-1084`, `:436-461` | S-M / M (pool page accounting is shared with Windows) |
| L3 | **Spin-yield waits** | #30's perf profile: `sched_yield` 15% and `DRM_SYNCOBJ_TIMELINE_WAIT` 10% of the draw-recording thread on Linux. Yield spins steal a hardware thread from guest threads when there are only 8 | draw pipe waits (`gpu/shim/gow3_threads.h`, `vk_draw_pipe.h`) | M / M |
| L4 | **Thread budget** | Guest threads + stage A + stage B + recorder + 2 copy threads + draw-prep workers + async shader and pipeline warm-up (`WarmupThreadCount(hardware_concurrency)`, `vk_pipeline_serialization.cpp:1068`) + vblank + audio on 8 hardware threads. Count runnable threads in a Deck run (`top -H` / perf sched) before tuning | — | S to measure |
| L5 | **AvPlayer join hang** (port PR #68) | Correctness: most starts hang after the first movie without it [report] | `gpu/shim/core/libraries/kernel/threads.h:29-46` | S / L |
| L6 | **RADV slow passes** (section 1.6) | Likely the largest single gain for the Deck and all Linux AMD users. Unknown cause: candidates are D32S8 HTILE / layout decompressions around sampled depth, feedback-loop layouts, tiny MRT passes with many barriers, the R8 upload path [inferred] | per-pass `GOW3_GPU_PROFILE=1` + RGP | M-L / M |
| L7 | **Black-box light flicker** (#40, also Windows AMD) | Correctness on all AMD | — | ? |

### 5.5 Handheld settings

| Setting | Deck value to start from | Why | Helps low-end desktop? |
|---|---|---|---|
| Output | `1280x800`. Fallback `1280x720` (gamescope letterboxes) if the game mishandles 16:10 (untested [inferred risk]) | native panel; 1.0 MP vs 8.3 MP at 4K | — |
| Render scale | 100 at first; then 67-75 (UE4 temporal upsampling) or output `960x600` + gamescope FSR 1 upscaling (no port work) | GPU load | yes (render scale) |
| Quality | `console`, then `medium` / `low` (shadow sizes `scripts/ue4_override.py:236-240`) | 8 CUs | yes |
| Effects resolution | 50 (`r.SeparateTranslucencyScreenPercentage`) | translucency / particles are fill-heavy | yes |
| Frame rate | 30, or 40 with the panel at 40 Hz (gamescope refresh slider) | 60 is out of reach; 40 is the usual Deck middle | 30 cap yes |
| Limiter | the port's own cap (`fps_limit` 30/40), **tick = cap** (L1), VSync on, `display_vrr=0`. Gamescope's limiter off: Steam's limiter added ~110 ms latency at 30 FPS in 2022 tests, and an in-game cap did not [web] | today's defaults are VRR-desktop values. "Auto: half refresh" with `display_vrr=1` gives 29 on a 60 Hz panel (`refresh/2 - 1`, fix-inventory "Auto frame limits") | yes (tick = cap on any fixed-refresh display) |
| `frames_queued` | 1 (default) | latency; 2 hurt the lows on PC | — |
| Background warm-up | `parallel_warmup` off, or fewer threads, while playing | shares 8 threads with the game | yes, ≤ 8 threads |
| Staging keep | 128-256 MiB (U1) | shared memory | iGPU |
| Measurement runs | fixed GPU clock (Game Mode performance menu "manual GPU clock") and fixed TDP; plugged in | repeatable numbers on a power-limited APU | — |

A **"Handheld" preset** in the launcher bundles these. Detect the Deck by DMI (`/sys/class/dmi/id/product_name`
"Jupiter" / "Galileo" [inferred]) or by `IsIntegrated()` with a ≤ 1280-wide display, and offer the preset rather than
forcing it.
