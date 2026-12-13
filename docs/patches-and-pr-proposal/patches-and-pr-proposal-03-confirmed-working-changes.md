Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 03

## 1. Confirmed working changes

### Summary

| ID | Name | User-visible effect | Test | Commits | Off switch |
|---|---|---|---|---|---|
| I1 | Boot at 4K instead of a live `r.SetRes` | Menus navigable at 4K | T-I1b (+ log in `i2-profile-4k`) | `ebf85f4` | opt-in `GOW3_UE4_BOOT_4K=1` |
| L5 | Drain the draw pipe before every queued command | No freeze (H1), no driver crash (C1) | T-race, T-L5 session 1 | `bc0e1d6` | `GOW3_DRAW_PIPE=0` avoids the race; no switch for the fix |
| R2 | rwlock handles through a hash set | Higher FPS / lows in heavy views (with R3) | T-R23 | `cf9e201` | none (behaviour-identical) |
| R3 | Pool free-page search hint | (with R2) | T-R23 | `2097554` | none (behaviour-identical) |
| V3 | Volumes rendered through 2D array views | Map ~70 → ~200 FPS, heavy-view lows ~60 → ~100 | T-V3, fog A/B | `1f18217` | bit 58 |
| P1 | Dirty register blocks scanned by word | ~+8% heavy view | T-P1 | `5cd037e` | none (behaviour-identical) |
| M1 | Pool views kept across a decommit (+ M1b) | No 2-5 s pacing episodes | T-H1 → T-M1, T-M1b | `40a416a`, `3c5704e` | bit 31 |
| V4 | Stencil plane writes reach the depth image | Box shadows gone | T-V4, T-V4b, RenderDoc | `769de12`, `423efc7` | bit 59 |
| C3 | Undefined render targets skip the first upload | Torch-into-view spikes 19 → 7-12 ms | T-C3b (live A/B) | `1024224`, `d9949cb` | bit 61 |
| D2 | Precise CPU writes into shader-written memory | Regular microstutter gone | T-D2b (across runs) | `1bc2dda` | bit 63 |

### I1. Native 4K: start the game at 4K instead of a live r.SetRes

- **Problem**: with `render_resolution=4K_native`, the main menu and the options menu stop accepting input part-way
  ("you can't go down past the item that lets you see the controls"); the debug menu's right column is unreachable.
- **Cause**: the port changes resolution live (`r.SetRes 3840x2160` ~10 s in). UE 4.21 computes the display metrics
  and work area once, from VideoOut only when `r.PS4Allow4kOutput` is set; otherwise a cached 1920x1080. Widgets
  laid out for 2160p sit outside the 1080p hit-test grid, so gamepad navigation cannot reach them (mechanism inferred
  from UE4 knowledge; the cached rect and the cvar check were verified in the 01.00 eboot). T-I1a / run 3: menus work
  at `native` (no live change), so the live change is the trigger.
- **Fix**: boot like a PS4 Pro on a 4K TV: patch "4K display metrics at boot" (two `je` → `nop nop` at image
  0xb69032 / 0xb6d696, `patches/MediEvil.xml`, disabled by default), VideoOut reports 3840x2160, no
  `GOW3_UE4_SETRES` (`run.py`). `video_out.cpp`: warn when a second open is refused; `sceVideoOutClose` ignores an
  invalid handle instead of closing the main port.
- **Evidence**: T-I1b, the user: "that fixed the menu-bug for 4k output, it can be navigated now" (scripted run with
  `GOW3_UE4_BOOT_4K=1`; that run left no log because of a script bug). Log side confirmed later in
  `i2-profile-4k.log`: `Patches: CUSA11227; 13 writes from [... '4K display metrics at boot']`, no `Native output:
  r.SetRes`, no `second open refused`. Indirect confirmation: when T-B1 ... T-D2b lost the switch, the user saw the
  menu bug again.
- **Files**: `patches/MediEvil.xml`, `run.py`, `gpu/shadps4/core/libraries/videoout/video_out.cpp`.
- **Switch**: opt-in `GOW3_UE4_BOOT_4K=1` with `render_resolution=4K_native` (set by `research\tools\launcher.cmd`
  and `run-game.ps1`; the launcher UI has no setting for it).
- **Risks**: fixed 01.00 addresses (the patch is only valid for eboot sha256 `a7e976d1…3b828`; `patches.py` gates the
  pool patch by hash, this one rides on the same title profile). Only 4K is covered (not 1440p / 1800p native).
  **Upstream 1.3.3 fixed issue #11 differently** (keeps the live `r.SetRes`, reports `GOW3_INTERNAL_WIDTH/HEIGHT` at
  the output size). We have not tested upstream's fix; our eboot reading says the display metrics ignore VideoOut
  unless `r.PS4Allow4kOutput` is set, which would make upstream's change insufficient, but upstream reports it works
  on a 4K TV. To settle with one run of upstream 1.3.5 before proposing anything.

### L5. Liverpool: drain the draw pipe before every queued command

- **Problem**: rare freeze on a frame (H1, ~2 min idle in the Graveyard) and crash in `nvoglv64.dll` under
  `vkCmdDrawIndexed` on the recorder thread (C1, ~4 min; also run 2 at a level load).
- **Cause**: `Liverpool::ProcessCommands` drained stage B only if its first `num_commands` check saw a command. A
  command queued by a guest thread just after that check (a buffer readback with `Finish()`, a flip) ran on stage A
  beside stage B: two threads in the scheduler. Outcomes: host copies left in an unsent chunk (freeze), or a draw's
  buffer binds and its draw split across command buffers (null index buffer in the driver).
- **Fix**: drain before each queued command, as the Bloodborne port does since 0.3 (`4d4d208`,
  `liverpool.cpp`, attributed in the commit). The drain returns at once when stage B is idle.
- **Evidence**: T-race (`t-race-drawpipe-off.log`): with the two-stage pipeline off, the same idle scenario ran ~9 min
  clean, against a freeze at ~2 min and a crash at ~4 min with it on. T-L5 session 1 (`t-l5-pipe-on-2026-10-18.log`),
  pipeline on, ~19 min, no fault, no freeze; the user: "a pretty long run, no crashes". FPS per 5 s median 102.3,
  p99 median 13.5 ms (vs 85.2 / 16.8 ms pipe-off). Cost: ~37 drains/s, 0.1% of stage A. Every later session in the
  docs (P0 16 min, R1 A/B, T-R23 ... T-D2b) ran on this fix with no C1 / H1 reported.
- **Files**: `gpu/shadps4/video_core/amdgpu/liverpool.cpp` (12 lines).
- **Switch**: none for the fix itself; `GOW3_DRAW_PIPE=0` disables the two-stage pipeline (and the race).
- **Risks**: the roadmap still lists it as "one more session to call it verified"; the docs never formally upgraded
  it, though later sessions are clean. Revert of the interim L4 (`684cd8f` → `a07f709`) must not be carried
  separately: the pair cancels out. **Upstream 1.3.4 / 1.3.5 fixed the same race class differently**
  (`Scheduler::SyncWithDrawRecorder` before stage A records, and logs "recorded while the draw recorder had queued
  draws" when it cannot wait). The two are complementary: ours removes the window at its source in
  `ProcessCommands`; theirs catches any stage A recording. Applies cleanly on `upstream/main`.

### R2. Runtime: validate rwlock handles through a hash set

- **Problem**: part of the low FPS / 1% lows in busy views (game threads, not the GPU threads, were the limit).
- **Cause**: every PS4 rwlock call validated its handle by walking a list of all rwlocks ever created, under one
  global mutex (`find_locked`, `src/runtime_rwlock.c`): 11.8% of the game's main thread (WPR `graveyard.etl`).
- **Fix**: live rwlocks in an open-addressing pointer set (≤ half full, rebuilt at 4x live, private tombstone);
  same lock, holders and error codes.
- **Evidence** (with R3, one launch): T-R23 (`t-r23-retry.log`, trace `graveyard-r23.etl`), same Graveyard spot as
  `wpr-graveyard`, 2,600-3,100 draws/frame, 70 windows each: FPS median 81.2 → **94.7**, lowest window 71.3 → 80.7,
  p99 median 16.7 → 14.6 ms (**+17% / +13% / -13%**). `find_locked` gone from the trace (main thread game code 71.6% →
  81.9%). The user: "the 1% lows seem much much better. When looking at an area that previously dropped to 50-60 fps
  1% lows, it's closer to 80." New unit test `tests/test_rwlock_registry.c` passes on the new code and on the old file.
- **Files**: `src/runtime_rwlock.c`, `tests/test_rwlock_registry.c`.
- **Switch**: none (behaviour-identical data-structure change, covered by the test).
- **Risks**: R2 and R3 were measured together; their individual shares are only known from the trace. The first
  launch of that build exited silently with code 5 at boot (S1); it happened again later on a build without new
  boot-time code, so it is not attributed to R2 / R3, but it is unresolved.

### R3. Runtime: start the memory pool's free-page search at a per-chunk hint

- **Problem / cause**: every direct-memory pool commit scanned the page map byte by byte from page 0 under the global
  memory write lock (`pool_take_locked`, `src/runtime_memory.c`): 7.5% of the busiest game thread, 28.7% of another.
- **Fix**: per-chunk `free_hint` (all pages below it in use); same first-fit result.
- **Evidence**: T-R23 as above; trace: `pool_take_locked` 7.5% → 0.3% and gone from the pool-heavy thread. Checked
  against the old functions on 200,000 random takes / gives (identical runs and maps; scratch harness, not in repo).
- **Files**: `src/runtime_memory.c`. **Switch**: none. **Risks**: the equivalence harness is not in the repo; a PR
  should add it as a test.

### V3. Texture cache: render volumes through 2D array views instead of expanding

- **Problem**: frame rate fell the longer one played; map / level select ~70 FPS; GPU "80% but cool".
- **Cause**: UE4 renders 3D volumes (translucency lighting volumes, volumetric fog grid, colour grading LUT) slice by
  slice as a 2D array and samples them as 3D. `ResolveOverlap` expanded on every switch: a new image plus a full
  upload from guest memory, twice per use (T-C1: ~9,760 expands and ~31 GB uploaded per 5 s, ~6 GB/s over PCIe).
- **Fix**: a 2D render target with one layer per slice of a same-sized 3D image renders through a 2D array view of
  the volume; barriers / clears use layer 0 count 1 for volumes.
- **Evidence**: T-V3 (`t-v3-volume-views.log`): expands 0 per window; heavy view 97 → 115-123 FPS, uploads 31 GB →
  0-15 MiB per 5 s, GPU-tick waits 32% → 0.1-0.4%. The user: map / level select "~70 → ~200 FPS", heavy-view 1% lows
  "~60 → ~100". Fog A/B with bit 58 (`t-v3-fog-heavy.log`), the user: "I see no difference, fog is definitely
  present with the fix on".
- **Files**: `vk_runtime.cpp`, `texture_cache/image.cpp`, `image_view.cpp`, `texture_cache.cpp`,
  `gpu/shim/gow3_toggles.h`, `src/runtime_memory.c`. **Switch**: bit 58 (288230376151711744).
- **Risks**: validation-layer run never done; a partial-slice clear clears the whole volume (logged).
  **Superseded upstream**: 1.3.4 shipped the same mechanism (`GOW3_VOLUME_VIEWS`, ~4,700 → ~90 rebuilds per 5 s) and
  1.3.5 limited it to drivers with `VK_EXT_image_2d_view_of_3d` (AMD Polaris crash, #18). It conflicts with ours in
  `texture_cache.cpp`, `image_view.cpp` and `vk_runtime.cpp`. **Not proposed**; when `lab` is rebased, take
  upstream's version and check with `GOW3_TEXCACHE_STATS=1` that the 240x135x64 fog grid at `0x206c000000` no
  longer expands (upstream's comment names the lighting volumes and LUT, not the fog grid; their ~90 left per 5 s
  could be it).

### P1. regs: scan dirty register blocks by word instead of bit

- **Problem / cause**: after V3 the heavy view was bound by stage A; 13.1% of it in `std::bitset` test/ref. glibc's
  `bitset` has `_Find_first` / `_Find_next`, libc++ (our clang64 build) does not, so `PostDraw` tested all 1,664 bits
  per draw (~2,800 draws/frame).
- **Fix**: 26-word array with a `countr_zero` `ForEach` (also used by `RegDelta::Capture`).
- **Evidence**: T-P1 (`t-p1-bitset.log`), heavy view ~2,750 draws/frame: 114-123 (T-V3) → **124-131 FPS (~+8%)**. The
  user: "1% lows are improved". Across runs, same spot.
- **Files**: `gpu/shadps4/video_core/amdgpu/regs.h`, `renderer_vulkan/vk_rasterizer.cpp`. **Switch**: none
  (behaviour-identical). **Risks**: low; the gain matters on libc++ builds (Windows clang64); on glibc it should be
  neutral. Linux build not tried by us.

### M1 (+ M1b). runtime_memory: keep memory pool views across a decommit (Windows)

- **Problem**: every ~30 s a 2-5 s burst of unsteady frame times (FPS halving); a broken effect often visible then.
- **Cause**: UE4 commits / decommits 64 KiB pool pages ~6,000 times a second. Each decommit unmapped a view of the
  guest memory section and each commit mapped a new one: views grew to ~15,000, and the kernel's section trims
  (`MiTrimSection` / `MiViewMayContainPage` on a System worker for seconds) blocked `RenderThread 1` on a push lock
  (WPR `heavy-episode-1.etl`, `effect-2.etl`; `t-h1-hostmap.log`: 64 KiB maps taking 1-17 ms during an episode).
- **Fix**: M1 (`40a416a`): a decommit keeps the view (`PAGE_NOACCESS`), a commit at that address takes the same
  physical pages back and only changes protection. M1b (`3c5704e`): pages of kept views are handed out last, so the
  kept view is rarely stolen (each miss had cost an 8-37 ms unmap).
- **Evidence**: T-M1 (`t-m1-poolviews.log`): unmaps 0 per window, regions level off (~13,400), minutes of flat pacing
  (stddev 0.25-0.6 ms), **no 2-5 s episodes**. T-M1b (`t-m1b-kept.log`): views ~3,400 (was ~13,400), kept-view unmaps
  52 in the whole run (was ~50 per 5 s), 2 slow host calls (max 2.6 ms). The user on T-M1b: "no prolonged bursts any
  more" (the separate camera-pan hitch remained: that is UE4 streaming, see section 3).
- **Files**: `src/runtime_memory.c`. **Switch**: bit 31 (2147483648) restores the old path.
- **Risks**: Windows only; touches the core guest-memory mapping (a bug here corrupts guest memory or faults). The
  "first cause" of the trims (view deletion vs view count) was not separated. No long (1 h+) session recorded.

### V4. vk_rasterizer: apply shader writes to a depth buffer's stencil plane

- **Problem**: a black, semi-transparent box on the ground near Dan at light sources, moving with his idle animation
  (V1, "shadows drawn as a big box").
- **Cause** (RenderDoc `v1-shadow_frame24679.rdc`): GCN keeps a depth buffer's stencil in a separate plane at its own
  address; the texture cache's D32S8 image covers only the depth plane. UE4 clears the stencil by a compute fill of
  that plane, which never reached the image, so the stencil kept the base pass's 0x80 and the moon's per-object
  shadow projections (stencil != 0 inside their volume) darkened their whole box.
- **Fix**: each depth bind records its stencil plane; a compute dispatch that rewrites a whole known plane (must start
  at the plane and be within 1/16 of its size, `423efc7`) marks it; the next bind copies the plane into the image's
  stencil aspect (`Runtime::CopyBufferToStencil`). Exact for uniform fills; other contents are logged
  ("Stencil plane ... rewritten by a shader").
- **Evidence**: T-V4 (`t-v4-stencil.log`): box gone with V4, back with bit 59, live A/B twice. First version matched
  too widely (`423efc7` fixed the plane check); T-V4b (`t-v4b-stencil.log`): box gone. RenderDoc with V4 on
  (`v4-shadow_frame14784.rdc`, `_frame17750.rdc`): the shadow mask holds a clean silhouette of Dan, sword and grass,
  no box. The user's "dynamic torch shadows missing with V4" was explained by the capture: the torches are unshadowed
  point lights; the "torch shadows" were the leak itself. The docs do not record the user accepting that explanation
  in words.
- **Files**: `renderer_vulkan/vk_rasterizer.cpp/.h`, `renderer_vulkan/vk_runtime.cpp/.h`, `gpu/shim/gow3_toggles.h`.
- **Switch**: bit 59 (576460752303423488).
- **Risks**: non-fill stencil contents (a shader writing patterns) would need detiling, not done; only seen with
  MediEvil's clears. Adds a buffer→stencil copy per bind after a rewrite.

### C3. texture_cache: targets made where an unmap freed images skip the first upload

- **Problem**: a frame-time spike every time the first torch comes into view.
- **Cause**: UE4's render-target pool decommits a pass's targets while unused; `UnmapMemory` frees the images; the
  next binding creates new ones, which start dirty and upload their (undefined) guest memory: per torch a 64 MiB
  RGBA16F + 32 MiB RGBA8 4K pair, ~33 ms of image refresh in the worst frame (T-P2, T-R1 `t-r1-refresh.log`).
- **Fix**: images created at an address an unmap freed are flagged `Undefined`; a render / depth target binding drops
  the flag and the dirty bit (no upload); any other first use uploads as before. `d9949cb`: the discard updates the
  flag without the texture cache mutex (the first version, T-C3, hung at boot: callers already held it).
- **Evidence**: T-C3b (`t-c3b-undefined.log`), the user: "Massive improvement." Torch-test windows skip 64-288 MiB of
  uploads per 5 s; worst frames 7-11 ms (a few 15-18) vs 19-20 ms in T-R1. **Live A/B** (03:57:46 off, 03:58:30 on):
  off, the pair re-uploaded 3 times per window, worst frames 19.2 ms; on, no re-uploads, 7-12 ms. The user: torches,
  glow and haze look as before.
- **Files**: `vk_rasterizer.cpp`, `texture_cache/image.h`, `texture_cache.cpp/.h`, `gpu/shim/gow3_toggles.h`.
- **Switch**: bit 61 (2305843009213693952).
- **Risks**: keyed by address only (set capped at 16,384 entries); a game that writes a render target's initial
  contents from the CPU into freshly committed memory, then loads it as a target, would lose that data. Not seen in
  MediEvil.

### D2. gpu: guest libc writes into shader-written memory without a GPU wait

- **Problem**: regular microstutter ("a lot of little tiny spikes all of the time"), worst in the heavy
  long-distance view.
- **Cause**: T-SF1 (`t-sf1-slow-frames.log`): slow frames wait ~2.5 ms on GPU ticks, almost all at
  `BufferCache::DownloadMemory` → `scheduler.Finish()`. T-D1b (`t-d1b-unmap-discard.log`): every download is a guest
  **write** fault, 25.8-27.4/s, ~4 KiB each, ~73 ms of GPU waits per second. T-D2 (`t-d2-fault-sites.log`): the
  writers are the runtime's `guest_memcpy` / `memset` (the game's libc) writing into six pages a shader wrote.
- **Fix**: the runtime keeps a bitmap of shader-written pages (set where `ObtainBuffer` marks a written binding
  GPU-modified, cleared on download or unmap). `guest_memcpy` / `memset` / `memmove` check the destination's bits; a
  hit hands the bytes to `BufferCache::PreciseCpuWrite`: written into guest memory through the backing view (no
  fault) and queued; the recording thread copies exactly those bytes into the GPU arena before the next draw or
  dispatch. No download, no `Finish()`. Idea after the Bloodborne port's `NotePreciseUpload` (no code taken).
- **Evidence**: T-D2b (`t-d2b-precise-writes.log`): synchronous buffer downloads **27/s → 0** for the whole run;
  ~130-200 precise writes/s (1.4-1.7 MB/s). Heavy long-distance view (2,800-3,000 draws/frame), T-D1b → T-D2b: FPS
  114-121 → 119-127, median 7.7-8.2 → 7.9-8.3 ms, **stddev 1.1-1.5 → 0.34-0.68 ms, p99 10.9-13.0 → 8.8-9.8 ms**;
  light views stddev down to 0.08 ms. The user: "The 1% lows are much more stable looking at the heavy long distance
  area, a significant improvement. The frametime graph in general looks significantly better, even outside of that
  area." No broken visuals reported.
- **Files**: `videoout/driver.cpp` (stats), `buffer_cache/buffer_cache.cpp/.h`, `vk_rasterizer.cpp/.h`,
  `gpu/shim/gow3_toggles.h`, `gpu/shim/gow3gpu.cpp`, `src/runtime.c`, `src/runtime.h`, `src/runtime_memory.c`,
  `tests/test_gpu_runtime_stubs.cpp`.
- **Switch**: bit 63 (9223372036854775808).
- **Risks**: **no live A/B happened** (correction 1): the evidence is across two runs at the same spot, both without
  the 4K boot patch. Adds a bitmap check to every guest `memcpy` / `memset` / `memmove` (one load when the hook is
  set); reserves and commits a 32 MiB bitmap (`VirtualAlloc`, Windows API in `runtime_memory.c`: Linux build to
  check). Ordering between the queue, downloads and guest memory is argued in the doc, not tested beyond the game.
  Writes through other paths (guest code storing directly, e.g. guest+0x20da4d0) still fault and download. Built on
  top of two diagnostic commits (`057afc6`, `537d86e`) and needs to be rewritten without them for a PR.
