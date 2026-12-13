Part of [plan-frame-pacing](../plan-frame-pacing.md) · section 05

## Stages (one change per launch, behind a switch defaulting to the old path)

| Stage | What | Verify |
|---|---|---|
| P0 | Measurement: Graveyard route, `-Samples`, `GOW3_PERF_DIAG=1`, no code change | Readback profile: images, copies vs CPU accesses; stage B profile in gameplay |
| R1 | Per P0 (likely: skip readbacks of images the CPU never touches) | Stage B EOP share, FPS / p99 vs baseline; no black surfaces (the user) |
| C1x | Texture churn, per measurement | `VirtualProtect` share, FPS / p99 |
| R1 done | Skip the EOP host copy wait in stale mode (`e384aa1`) | Verified: stage B EOP share 19.7% → 0; FPS unchanged (limit moved upstream); no visual issues (the user) |
| R2 | rwlock handle lookup O(1) | `find_locked` share on game threads; FPS / p99 |
| R3 | Pool free-run search with a hint | `pool_take_locked` share; FPS / p99 |



### T-M1b result (2026-10-18 18:29-18:39, launched by Claude with the user's go; build `3c5704e`; log `data/t-m1b-kept.log` + `.times`)

95 in-game windows. **Views ~3,400** (T-M1 ~13,400; boot 2,356 vs 4,546), **52 kept-view unmaps in the whole run**
(T-M1 ~50 per 5 s), kept 436,826 vs reused 441,680, **2 slow host calls** in game (max 2.6 ms). Worst frame per
window: 41 ≤ 15 ms, 44 15-25 ms, 10 > 25 ms; none of the 10 has slow host calls. They are:
- 18:31:12-18:33:09: frames of 0.2-1.6 s with texture cache churn (+431..+756 images, ~1 GB uploads per 5 s), a few
  compiles: content loading / streaming. The `Stall:` lines attribute almost none of it to the port's waits
  (readback, GPU ticks, recorder, host copies, compiles): the time is spent elsewhere (likely the game's own loading;
  unconfirmed).
- 18:37:43 and 18:38:37: single 81-83 ms frames, no host calls, compiles, texture activity or port waits.
Asked the user where these happened (loading / transition / the camera-pan spots).

**The user, on T-M1b:** the repeatable hitch is still there, as are others when looking in certain areas; no
prolonged bursts any more; 18:31-18:33 was panning back and forth at the hitch spot (1% lows ~40 FPS, average ~200);
the broken effects are dynamic / spot-light shadows. The 18:33:07 stalls (`gamepad connected`) were the DualSense
being switched back on after it idled off: written off.

Stall reports of the panning hitches (full `Stall:` blocks): two kinds.
- **A, streaming**: 504-626 ms frames with **195-273 images registered and 300-400 MB of image uploads in that frame**
  (GPU thread 60-110 ms on CPU; image create 3-8 ms, refresh 9-13 ms, resident 5-17 ms): UE4 streaming textures /
  mips in. `TextureCache::UnmapMemory` frees every image in a guest range the game unmaps (pool decommits when mips
  stream out), so each stream-in is a new image and a full upload.
- **B, no GPU work**: 1,642 / 257 / 143 / 81 ms frames with 0 images, ~0 uploads and the port's waits near 0: time
  on the game's side or uncounted; needs a trace of one.
**Diagnostic C2** (`GOW3_TEXCACHE_STATS`): per report, images freed by guest unmaps and how many of them are created
again within ~30 s (count, MiB), and the top 8 created images by description (size, type, format, levels / layers,
tiled / linear, binding). If most stream-in uploads are re-creations, the cache to add is: keep images freed by an
unmap, and on re-creation at the same address with the same description and unchanged guest data (hash), reuse them
without an upload. Test T-C2: pan at the hitch spot; F9 (ring buffer) right after a kind B frame.

### T-C2 result (2026-10-18 18:50-18:53, launched by Claude with the user's go; build `9a3127a`; log `data/t-c2-recreate.log` + `.times`; ring trace `pan-1.etl` saved 18:51:41.6)

The user: the hitch happens when one of the broken shadows is generated; panning back and forth creates / destroys it
over and over; a working shadow would be created once. The create lists agree:
- **Shadow depth maps re-created repeatedly**: `512x512 D16Unorm depth target` 67 times in one 5 s window (18:52:34,
  68 re-creations of addresses freed by guest unmaps); `256x256 D16Unorm L1/6 depth target` (point-light cube shadow)
  31 times with `256x256 R16Unorm L1/6 storage` 24 times (18:51:24): the same memory used as depth and as a 16-bit
  colour storage image (compute). UE4 takes shadow depth targets from transient memory while the light is in view.
  The depth / colour R16 aliasing is also the **prime suspect for V1** (black box = the projection reading wrong data).
- **4K render targets re-created continuously** (18:51:44-18:52:14): `3840x2160 R8G8B8A8Unorm` and
  `R16G16B16A16Sfloat` render targets, 10 each per 5 s, ~860 MiB per 5 s freed by guest unmaps and created again,
  each new image uploading its guest memory first.
- **The 0.5 s panning stalls** (195-268 images, 300-400 MB in one frame): mostly first-time BC1 / BC5 textures at
  many sizes (texture streaming), only 2-35 re-creations in those windows; all uploaded within the frame.
- Kind B: a 2,775 ms frame at 18:51:16 with 0 images / uploads (in `pan-1.etl` if the ring held ~25 s).

Reading the code for these (no launch):
- New images start `Dirty`, so a re-created render / depth target first uploads its guest memory; the image freed by
  the unmap was never written back (`UnmapMemory`: "TODO: Download image data back to host"), so that memory only
  holds stale CPU-side data. Candidate fix C3: skip the first upload of an image created for a render / depth target
  binding (toggle). Saves ~170 MB/s here; not the 0.5 s stalls.
- `ResolveDepthOverlap`: a depth image bound as **storage** is re-created as a colour image (R16 for D16) and copied
  (`CopyColorAndDepth` → `CopyImageWithBuffer` via a 128 MB device buffer without maintenance8); bound as a depth
  target again, it is re-created as depth and copied back: a second ping-pong, like the volumes (V3), for the cube
  shadow maps. The copies handle layers and aspects correctly as written, so V1 is not simply a lost layer: needs a
  RenderDoc capture of the projection draw (what it samples, blend state).

`pan-1.etl` (ring buffer, ~95 s ending at the save 18:51:41.6; no thread-start events, so tids by role: 38532 render
thread, 2408 game thread, 41168 stage A, 45768 stage B, 3392 recorder; outputs `pan-1-slices.txt`): around the
2,775 ms frame (trace s 212.7-215.5) **no thread stops**: work cores flat, the render thread off CPU 170-250 ms/s in
its usual short waits, the game thread ~50% idle as always, stages A / B cycling normally. Kind B is not a stall of
the game or the GPU pipeline threads: the time is lost around presentation (flip / video out), or the frame is not
counted. Lower priority; next look: the presenter / flip path (`vk_presenter.cpp`, `videoout/driver.cpp`) and
PresentMon for the same moment.

### Panning stall anatomy (2026-10-19, `pan-1.etl`, no launch)

The ring trace holds ~60 s of data (its first ~35 s overwritten). The only sustained anomaly is the **game thread fully
busy for 0.7 s** (slices 59.1-59.8; 0.87 cores vs 0.14 normally), which matches the 654 ms stall at 18:51:04 if the ring
ends ~1 s after the F9 save print. Its samples: 48% game code (hottest block eboot 0xa22000, then 0x963200, 0x737400),
12% memcpy / memset, **14% page faults / memory manager** (normal 3%) and **14% thread synchronisation** (libwinpthread /
ntdll): mostly UE4's own streaming work on the game thread, ~28% port overhead (first touches of fresh pool pages,
the pthread layer); the GPU thread adds 60-110 ms for the 200-270 new images. (Ghidra: the project is imported without
auto-analysis, so DecompileAt created functions at the mid-function sample addresses; needs function starts first.)

UE4 config (`PS4Engine.ini` via the override pak; device profiles in pakchunk0): `r.GarlicHeapSizeMB=2600`,
`r.Streaming.MaxTempMemoryAllowed=35`; profiles set **`r.Streaming.PoolSize` 400 / 600 / 800**, and some
`r.Streaming.AmortizeCPUToGPUCopy=1` / `r.Streaming.MaxNumTexturesToStreamPerFrame=1`. A PS4 1080p pool at 4K output
thrashes: panning back and forth re-streams the same mips (T-C2: ~22 large re-creations per 5 s). Tests (cvars via
`GOW3_UE4_CVARS`, one per launch): **S1** amortize streaming (`r.Streaming.AmortizeCPUToGPUCopy=1;
r.Streaming.MaxNumTexturesToStreamPerFrame=4`), **S2** a larger pool (`r.Streaming.PoolSize=1600` with a larger
`r.GarlicHeapSizeMB` and `GOW3_DMEM_MB`; check the memory budget first).

**S1 result (2026-10-19 01:27-01:31, launched by Claude with the user's go; log `data/t-s1-amortize.log`):** the user:
"somewhat improved, but I can pretty consistently create a stutter in the same spot". Stall frames unchanged in kind:
panning bursts of 661-1,009 ms with 197-282 new images and 318-395 MB of uploads in one frame, and a 3,283 ms frame with
no GPU work (kind B). Amortizing does not split these: they are whole groups of textures evicted when panning away
(T-C2: up to 362 images / 709 MiB freed by unmaps per 5 s) and reloaded at new addresses. Memory budget for S2: the
game expands one memory pool with all direct memory (5,301,534,720 bytes = 5,056 MiB, `GOW3_DMEM_MB` unset; the port
accepts up to 16 GiB); `r.GarlicHeapSizeMB=2600` and the streaming pool live inside it. S2: `GOW3_DMEM_MB=7104`,
`r.GarlicHeapSizeMB=4600`, `r.Streaming.PoolSize=1600`.

**S2 result (2026-10-19 01:37-01:41, launched by Claude with the user's go; log `data/t-s2-pool.log`):** the game took
the memory (pool expanded by 6,912,147,456 bytes). The user: small back-and-forth pans no longer re-trigger the
stutter; a larger pan away and back does; GPU usage higher in a heavy area. Stalls: bursts of 502-623 ms (S1 661-1,009)
with the **same groups every time** (198 / 202 images ~360 MB, 277 / 282 images ~310 MB, in S1 and S2 alike); textures
freed by unmaps 5.0 GiB (S1 6.3). A fixed group of assets loads when the view turns toward an area and unloads when it
turns away, with hysteresis: UE4 visibility / region streaming, not the texture pool. Each costs ~0.5 s here (200 new
GPU images, ~360 MB uploads, the game thread's own loading work, page faults).

**Kind B is the Load Game dialog.** Every multi-second frame with no GPU work (T-M1b 1,642 ms, T-C2 2,775 ms, S1 3,283 ms,
S2 4,913 ms) ends the moment a save is chosen in the SaveDataDialog list; the game presents no frames while the port's
system dialog is open. Not a gameplay hitch.

**Test-run default from 2026-10-19 (the user: keep the larger pool, it probably needs to be at 4K):** `run-game.ps1`
sets `GOW3_DMEM_MB=7104` and `GOW3_UE4_CVARS=r.GarlicHeapSizeMB=4600;r.Streaming.PoolSize=1600` unless `-Ps4Memory`
is given; `-Env` cvars are appended. To do later in the port itself: size the pool with the render resolution
(`scripts/ue4_override.py`, `run.py` patch requirements), not only in the test script.

### The panning stall is a wait chain, not work (2026-10-19, `pan-1.etl` + Ghidra, no launch)

The game thread's hot "loop" (eboot 0xa22070) is a one-line `IsLocked` (`return atomic flag @0x6b15ed8 != 0`, MFENCE
around the load); its neighbours, reached through a function table at 0x5ababa0, are `Lock` (0xa21f50) and `Unlock`
(0xa22030), which act only on threads other than the game thread (thread id vs 0x684be08) and count holders at
0x6b15ee8. During the 0.7 s stall the game thread (2408) spins on it, switched in 1,632 times; the other threads add only
0.01-0.15 cores. Workers 47264 / 16152 / 31188 / 46496 / 28868 compute almost nothing (8-23 samples each in 0.7 s, mostly
the tracer's own stack walks, plus file-cache reads, memcpy, page faults) but are readied ~500-1,500 times each in that
second, all `UserRequest` waits: a chain of tiny handoffs (28868 → 46496 → workers → game thread), ~0.6 ms off-CPU per
wake, no scheduling delay. Guest sync maps to libwinpthread (`runtime_mutex.c`, `runtime_sema.c`, event flags in
`runtime_extra.c`); its timed waits use `WaitForSingleObject` with millisecond timeouts at the default Windows timer
resolution (the port never calls `timeBeginPeriod`), so a sub-millisecond guest timeout can take 1-15.6 ms. Port sleeps
(`compat_sleep_ns`) use a high-resolution waitable timer and are not affected.
Diagnostic `9380965`: `GOW3_WAIT_SITES=1` records every guest wait (sleep, yield, cond wait / timed wait, semaphore,
event flag, mutex lock) per call site with requested and actual time, reported by time spent per 5 s. Test T-W1: pan at
the hitch spot with it; compare the stall windows with calm ones.

**T-W1 (2026-10-19 02:15-02:21, launched by Claude with the user's go; build `9380965`; log `data/t-w1-waits.log`):**
4K memory defaults; panning stalls 517-703 ms (170-279 images, 309-396 MB). Wait sites (summed over all threads, so idle
waiters dominate the totals): `cond_timedwait` guest+0x70b37a ~3,500-4,000/s at 6-8.6 ms each, calm and stall alike;
`usleep` sites take their requested time (+0.3 ms: the port's sleeps are fine); in stall windows `cond_wait` at
guest+0x5ddc0f4 averages 9.6 ms (calm 0.7 ms) and guest+0x355152b 17-143 ms. The two busiest sites were host addresses:
the POSIX wrappers (`posix_cond_wait`, `posix_mutex_lock`, 115k-313k locks/s in stall windows) hid the guest call
sites. Fixed in the diagnostic (`posix_*` exports measure themselves; timed waits record time to the deadline).
Re-run needed (T-W2).

**T-W2 (2026-10-19 02:23-02:42, launched by Claude with the user's go; build `a2cb3a3`; log `data/t-w2-waits.log`):**
stalls 500-638 ms (195-280 images); heavy view 120-125 FPS at ~2,900 draws/frame, GPU ticks 1-3%.
- **No timer rounding:** timed waits end before their deadlines (requested 8-14 ms, actual 7-8 ms); sleeps exact.
- **Stall windows: waits get longer** at the same sites: `cond_wait` guest+0x70b46c (the busiest; likely UE4's
  event wait for task threads) 0.8-3.8 ms → 9.6 / 21 ms at 5-10k waits/s; guest+0x5ddc0f4 0.7 → 31 ms. Threads wait
  longer for a signal: what they wait for is late, not the wait itself.
- **Heavy view:** render thread's query spin `usleep(0)` guest+0x689c89 1.24 M/s; task handoffs at 0x70b46c 16.8k/s
  (0.84 ms); mutex guest+0xf5a7ce 179k/s; contended mutex guest+0x676c41 ~150/s at ~3 ms always.
- Not covered yet: `sceKernelWaitEqueue`, where UE4's RHI waits for GPU events (end of pipe, flips). Added (kind 10,
  `equeue_wait`). T-W3: same route; if equeue waits grow in stalls, the late signal comes from the port's GPU pipeline.

**T-W3 (2026-10-19 02:43-02:47, launched by Claude with the user's go; build `ff78bdf`; log `data/t-w3-waits.log`):**
- **Heavy view (the user's theory, confirmed):** `equeue_wait` guest+0x6885e7 (60 ms timeout) ~123/s = once per frame
  at ~122 FPS, **3.8-4.1 ms each** (calm ~1.3 ms); guest+0x69c1ac ~360/s at ~0.95 ms. Port counters: GPU ticks 1-3%.
  The game's render side waits about half of each ~8.2 ms frame for frame-completion events from the port's
  pipeline (stage A decode, stage B, recorder), not for the GPU; the render thread's `usleep(0)` query spin (1.2 M/s)
  is the same wait. Lever: stage A / B per-draw cost and parallelism (plan-gpu-threading.md, P1 follow-ups).
- **Panning stalls:** equeue waits do not grow (1-3.5 ms, as calm); the game's own waits do (guest+0x5ddc0f4 7-33 ms,
  guest+0x70b46c up to 5 ms). The stall chain is among the game's threads (asset loading), not the port's GPU pipeline;
  the port-specific share found so far is page faults (~14%) and pthread overhead (~14%) of the game thread's time.

### P2a profile and fix P2 (2026-10-19)

**P2a** (launched by Claude with the user's go; `run-game.ps1 -Samples`, heavy view windows 31-41: 125-134 FPS,
~2,800 draws/frame; samples `research-data\samples\p2a-heavy-profile`, symbolized `*-symbolized.txt`):
- **Stage A is no longer the limit:** ~19% yielding in `Liverpool::Process` (idle, waiting for submissions), ~9%
  condition-variable waits in `ProcessGraphics`; `PostDraw` 21.8% inclusive, of which `CollectRingBindings` 10-18%
  (constant buffer region lookups `cached_region` / `vma_index`, `CopySparseSerial` 4.4%), with **stage A blocked on
  the runtime memory lock** in `vma_index` (SRW shared acquire waits; the game's pool commits take the write lock).
- **Stage B (busy ~92%) is:** ~38% draw work (`RunDrawPacket`); **~20% spinning in `ProcessDownloadImages` →
  `WaitHostCopies` at every end of pipe** (`RunEventWriteEop`); ~13% `SubmitFlip` waits; ~12% GPU fence waits.
**Fix P2** (`texture_cache.cpp`, toggle bit 60 = 1152921504606846976): an end of pipe with no image to download and
no readback ready to publish skips the host copy wait (it protects nothing then); with readback work it still waits
(R1 skipped those too and broke the torches). The guest's fence keeps its order on stage B through
`SignalAfterHostCopies` (recording thread, after the copies, kicks recording). Stats: "end of pipe with readback work
... without (skipped)". Test T-P2: heavy view FPS / lows; torches, UI and particles must look unchanged; live A/B.
Next candidates: the runtime memory lock in stage A's region lookups; stage B's draw work.

**T-P2 (2026-10-19 03:19-03:32, launched by Claude with the user's go; build `060743e`; log `data/t-p2-eopskip.log`):**
96% of ends of pipe skip (menu: 82,813 skipped vs 3,753 waited per 5 s, ~17k/s). Live A/B at the same heavy spot
(~3,010 draws): off 118-122 FPS, on 120-124 (~+2%); worst frame per window off <= 19 ms, on 28.7 / 31.0 / 41.8 ms at
view transitions. The user: general performance and lows better outside the heavy area, **stutter amplitude much
higher**; "the big stutters happen when a torch goes from not being in view to being in view". **P2 made opt-in**
(`GOW3_IDLE_EOP_SKIP=1`). The 41.8 ms frame (torch coming into view): 3 images registered, **100.8 MB image uploads,
33 ms in image refresh**: whole render targets uploaded again (~3 x 32 MB 4K RGBA8 or ~1.5 x 64 MB RGBA16F). Suspect:
fire distortion (heat haze) sampling a scene colour copy that goes through guest memory (linear readback / write-back
marking it dirty), the user's framebuffer-through-system-memory pattern. Diagnostic: refresh report (top re-uploaded
images by bytes, usage, dirty reason). Test T-R1: torches in and out of view.

**T-R1 (2026-10-19 03:34-03:40, launched by Claude with the user's go; build `e385484`; log `data/t-r1-refresh.log`):**
the user: with no torch on screen, bringing even one into view spikes the frame time; with one already on screen,
more torches add nothing. Torch-test windows (03:37:11-03:37:46, worst frames 19-20 ms, under the 40 ms stall report):
per torch coming into view, **0x20a0000000 3840x2160 RGBA16F (64 MiB) and 0x2086000000 3840x2160 RGBA8 (32 MiB)
uploaded again, "CPU dirty"**, 2-5 times per 5 s, refreshed at the colour target binding (`vk_rasterizer.cpp`
UpdateImage before FindRenderTarget, so no usage flag yet). Also visible: the torch flames are a video (1920x1088 R8
and 960x544 R8G8 planes, six of each, refreshed ~5/s each: AvPlayer frames), which is why the first torch matters.
Cause: UE4's render target pool decommits a pass's targets while unused; `UnmapMemory` frees the images; the next
binding makes new images, which start dirty and upload their undefined guest memory. **Fix C3** (`1024224`, toggle bit 61
`UndefinedTargets` = 2305843009213693952): images made where an unmap freed images are `Undefined`; a render / depth
target binding skips their upload; any other first use uploads as before. Test T-C3: torches in and out of view, live
A/B; check that effects (fire, distortion) look the same.

**T-C3 (2026-10-19 03:49, build `1024224`): hung at boot** (the discard took `mutex`, which some callers of
FindRenderTarget / FindDepthTarget hold; std::mutex). Fixed in `d9949cb` (atomic flag update, no lock).
**T-C3b (2026-10-19 03:52-03:56, launched by Claude with the user's go; build `d9949cb`; log
`data/t-c3b-undefined.log`): the user: "Massive improvement."** Torch-test windows skip 64-288 MiB of uploads per 5 s
(mostly 96-98 MiB per torch coming into view: the 64 + 32 MiB pair); worst frames there 7-11 ms (a few 15-18 ms),
p99 4.8-10 ms (T-R1: worst 19-20 ms); heavy view ~120-134 FPS, worst ~11 ms.
The user: torches, glow and haze look as before. **Live A/B (03:57:46 off, 03:58:30 on), torch swings:** off: the
64 + 32 MiB pair re-uploaded 3 times per window, worst frames 19.2 ms; on: no re-uploads, worst frames 7-12 ms. C3
kept on by default.

### Step 1: heavy view, stage B (2026-10-19, the user: "1 then 2")

P2a stage B inclusive: `RunDrawPacket` 37.8% (`DrawRecord` 11.3%, `BindResources` 7.3%, `ResolveVertexBuffers` 5.6%
of which nearly all `vma_index`, `BindTextures` 2.6%); `vma_index` ~5% in stage A too, plus SRW lock waits. The region
cache (8 entries per thread) was valid for one table-wide generation, bumped at every exclusive lock: UE4's ~6,000 pool
commits / s emptied it constantly. **Fix L1** (`runtime_memory.c`, toggle bit 62 = 4611686018427387904): generations
per 16 MiB bucket (64K hashed counters) bumped in `vma_insert` / `vma_erase` / `split_at`; a cached region stays valid
while its buckets are unchanged; still no cached answers while a writer holds the lock. Test T-L1: heavy view FPS,
live A/B; watch for crashes (a stale "mapped" answer would fault a GPU thread).
**T-L1 (2026-10-19 04:08-04:14, launched by Claude with the user's go; build `0705e49`; log `data/t-l1-buckets.log`):**
live A/B at the same heavy spot (~2,900 draws/frame): L1 on 123-125 FPS, median 7.9-8.2 ms, p99 10.2-10.9 ms; off
120-126 FPS, 7.8-8.1 ms, 10.0-10.4 ms; stage B busy ~91% both. The user: roughly the same, 1% lows the same. **No
gain: reverted** (`bc60b8b`). In a steady view the region cache already hits; `vma_index`'s share comes from lookups
the cache does not serve. Stage B at ~425k draws/s is ~2.1 us per draw of which ~45% is waiting (end-of-pipe host copy
wait, flip, GPU fence) and ~55% draw work spread over `DrawRecord`, `BindResources`, `RunDrawPacket` itself: no single
hotspot left; the remaining lever is structural (splitting stage B's work across threads, plan-gpu-threading.md).

### Bloodborne item #1: targeted host copy waits (2026-10-19, the user: "port over anything from them that applies")

Bloodborne 0.3x notes the guest range every deferred host copy reads (64 KiB granules, 4096-slot table) and lets a
command-processor WRITE_DATA wait only when a pending copy reads its range; fences still wait for all. Ported as
`a2a81fe` (toggle bit 62 = 4611686018427387904 restores the full wait; frame stats print "N/frame skipped").
**T-B1 (2026-10-19 08:49-08:55, launched by Claude with the user's go; build `a2a81fe`; log
`data/t-b1-targeted-waits.log`):** heavy view (~2,830 draws/frame) 130-132 FPS, worst frame ~12 ms; host copies still
9% of stage A with 115-123 waits per frame, **1 per frame skipped**. WRITE_DATA is not where MediEvil's host copy
waits come from. Kept (harmless, correct); `338e0a0` adds a per-caller report of the waits (`GOW3_PERF_DIAG=1`,
"Host copy waits:" lines) to find the callers that do wait before porting the next item.
The user (T-B1): 1% lows higher on average in lighter areas, but the frame time spikes longer, as with P2. The log
does not show it: per-second p99 and worst frame by FPS band match or beat T-L1 / T-C3b (e.g. 180-230 FPS: p99
5.4 ms vs 8.3 / 5.8), but it has no measure of spike length and the runs took different paths. Only one WRITE_DATA
a frame skips its wait, so a mechanism would be that one wait used to finish the frame's copies before the next
fence. `90d7604` adds the longest run of slow frames to the pacing line; next: live A/B of bit 62 at a spike spot.

### Upload audit: what is copied from system RAM to the GPU (2026-10-19, logs only, no launch)

The user asked which large items are copied to VRAM that a PC build would keep there. From the `GOW3_TEXCACHE_STATS`
refresh sites of T-R1, T-C3b and T-L1:
- **The intro movie, every run.** Six 1920x1088 R8 + two 960x544 R8G8 images (the NV12 planes of a 1080p H.264
  frame), "CPU dirty", re-uploaded 30 times a second: ~85% of all texture re-upload bytes (11.7 GiB of Y planes per
  run), ~90 MiB/s. It lasts exactly 40 stats windows (200 s) in all three runs: `gameintro.mp4` is 1920x1080, 30 fps,
  197.2 s. So the intro plays to its end in the background, well into gameplay (the heavy view included), each frame
  decoded on the CPU (FFmpeg, then NV12 conversion), copied into guest memory and uploaded; the game also renders it
  (a refresh needs a bind). Twice per run, as it starts, `AvPlayerSource::Stop` logs "already stopped". Lead: the
  game's skip is not reaching the player (Stop refused, or never called). `6fd8e15` traces every player call
  ("AvPlayer ..." lines) for the next run. (The 1984x1088 / 992x544 pair: `credits.mp4` / the 1980-wide logo.)
- **After the movie ends, texture uploads are ~0** in steady gameplay (heavy view included): the textures stay on
  the GPU. The 3840x2160 RGBA16F / RGBA8 refreshes (a few per run) are the targets C3 already covers.
- **Buffers:** not measured per second until now (only in Stall lines). The ~115 host copy waits per frame are buffer
  uploads (UE4 constant and dynamic vertex buffers the CPU writes every frame); those are new data each frame, so they
  are not "kept in VRAM" candidates, but the double copy (guest memory -> staging -> device-local) is the PS4 shared
  memory model emulated. `55146e6` adds "Uploads: images / buffers MB/s" to the frame stats to size it. The PC
  answer would be letting the GPU read those pages directly (VK_EXT_external_memory_host import, or writing them into a
  host-visible stream buffer as Bloodborne does for uniforms); a later item.

### Buffer copies and Resizable BAR / SAM (2026-10-19, code + vulkaninfo, no launch)

The user: the buffer double copy sounds inefficient; SAM / ReBAR may help; as the CPU side gets faster the bulk copies
will be what is left. **ReBAR is on** on the test PC: memory type 4 (DEVICE_LOCAL | HOST_VISIBLE | HOST_COHERENT)
sits on the full 23.57 GiB VRAM heap (without ReBAR NVIDIA exposes a 256 MiB heap for it).

How a guest buffer reaches the GPU today (`BufferCache::ObtainBuffer`):
- **Read-only, <= 16 KiB (`STREAM_THRESHOLD`), not GPU-written** (UE4 constants, most per-draw data): one CPU copy
  from guest memory straight into the 128 MiB stream buffer, `MemoryType::Stream` = VMA "prefer device" + host
  sequential write, which with ReBAR is VRAM. Already the SAM path: one copy, no GPU copy, no render pass break.
  Copied on every bind, dirty or not (no tracking).
- **Anything else** (larger or GPU-written: vertex / index / structured buffers): a sparse device-local arena; the
  dirty ranges (write tracking by page protection) are copied by the CPU into a host staging buffer
  (`HostUncached`, system RAM), then `Runtime::CopyBuffer` copies staging -> arena on the GPU. **That copy ends the
  open render pass** (`vk_runtime.cpp:116`): at 4K the targets are stored and loaded again.

What ReBAR can and cannot change:
1. *Arena writes straight into VRAM* (map the arena's backing memory from type 4, CPU writes in place): saves the
   GPU copy and the render pass break, not the CPU copy. Unsafe as is: the GPU may still be running earlier
   submissions that read the old contents (the staging copy is ordered on the GPU timeline; a CPU write is not), and
   our guest fences signal once the copies are done, not once the GPU is. It would need a wait for the GPU tick of
   the last reader of those pages: a stall.
2. *Larger read-only buffers through the stream buffer* (raise `STREAM_THRESHOLD`, a bigger ReBAR stream buffer):
   one CPU copy into VRAM, no staging, no GPU copy, **no render pass break**. Cost: stream copies are made on every
   bind, so a large static vertex buffer bound every frame would be copied every frame. Needs the per-region data
   (`GOW3_BUFFER_STATS=1`: stream vs arena bytes, bytes actually re-uploaded) to pick a threshold, or a hybrid
   (stream only ranges that are dirty).
3. *Zero copy* (import guest memory with VK_EXT_external_memory_host, the GPU reads system RAM over PCIe): removes the
   CPU copy too, the PS4's own model. Every GPU read then crosses PCIe (vertex data read per draw at 4K), and the
   guest may rewrite memory the GPU is still reading (same fence issue as 1). A research item, not a first step.
4. *Staging in VRAM* (type 4 for `HostUncached` uploads): the CPU copy writes over PCIe, the GPU copy is VRAM ->
   VRAM. Small: the CPU work is the same.

The CPU-side cost (the copy itself, the protection faults that track dirtiness, the waits) is the same for 1, 2 and 4;
the gains are on the GPU timeline (copies, render pass breaks) and in stage B (fewer copy commands and barriers).
Measure first, next launch: `GOW3_BUFFER_STATS=1` (stream / arena / re-uploaded MB per region), `GOW3_PERF_DIAG=1`
(`fde3624`: render passes ended by caller; host copy waits by caller), the new "Uploads: images / buffers MB/s".
If arena uploads break many passes per frame, option 2 (for read-only uploads during a pass) is the first change.

### T-U1: uploads, intro trace, bit 62 A/B (2026-10-19 17:1x-17:26, launched by Claude with the user's go; build `fde3624`; log `data/t-u1-uploads.log`)

- **Intro:** the game starts `gameintro.mp4` at 19.1 s (after the logo, stopped and closed normally) and **never
  stops or closes it**, not on the skip, not at its end, not at exit; its frames uploaded for 41 windows (205 s).
- **Heavy view** (~2,830 draws/frame, 127 FPS, median 7.8 ms, p99 10.5 ms, no frame over 11.7 ms): buffer uploads
  380 MB/s (~3 MB/frame), images 0. Render passes ended per frame: ~264 by barriers (`Runtime::FlushBarriers`),
  ~216 by target changes (`BeginRendering`), ~4 by buffer upload copies: uploads are not what breaks passes. Host
  copy waits: ~113/frame at the end-of-pipe readback check (`texture_cache.cpp:235`), ~17% of stage B.
- **Bit 62 A/B** (targeted waits off 17:22:56-17:25:28, same spot): median 7.74-7.85 vs 7.75-7.81 ms, p99
  10.1-10.7 vs 10.4-10.6 ms. The user: about the same. No effect either way.
- The user: very far draw distances bring the worst 1% lows with low GPU use; microstutter (a frame time graph with
  regular spikes) feels worse than a lower steady rate ("a steady 110 feels better than a stuttery 130").

**Occlusion culling is effectively off.** The port answers every occlusion query "visible" at decode
(`liverpool.cpp:1129`, see "What the render thread waits for"): UE4 then draws every primitive in the frustum,
hidden or not, and also draws a bounding box per query that does nothing here. With stage B the limit (~2.1 us per
draw), unneeded draws cost CPU, not GPU: the user's far views. Next run (`GOW3_SLOW_FRAMES=1.2`, build after
`fde3624`) counts the queries per frame and what the slow frames differ in. Then: A/B `r.AllowOcclusionQueries=0`
(removes the query boxes and the occlusion wait, culls nothing less than now), and the larger item: **real occlusion
results** (Vulkan occlusion queries between the ZPASS_DONE dumps, results written to the guest when the GPU has
them), which would let UE4 skip the hidden draws as on PS4.

### T-SF1: what the slow frames do (2026-10-19 ~17:35-17:44, launched by Claude with the user's go; build `7d3d288`; log `data/t-sf1-slow-frames.log`)

`GOW3_SLOW_FRAMES=1.2` (+ `GOW3_PERF_DIAG=1`). The user: the heavy view and the far-draw-distance view are the same
area. 3,115 slow frames (> 1.2x the window median) against 878 samples (every 100th frame; mostly lighter views):

| median | slow frames | samples |
|---|---|---|
| frame | 10.1 ms | 4.8 ms |
| occlusion queries / frame | 140 | 7 |
| render passes ended / frame | 507 | 149 |
| stage B busy | 72% | 80% |
| waiting on GPU ticks | **2.5 ms** (90% of slow frames > 1 ms) | 0 (6% > 1 ms) |

(Draws and stage A time read 0: a bug in the line, fixed in the next build.) The GPU tick waits are almost all one
site: **`buffer_cache.cpp:214`, `BufferCache::DownloadMemory` → `scheduler.Finish()`**: a GPU-written buffer range the
guest touches is copied back synchronously, waiting for the whole GPU. 3,950 downloads in the run, ~40 a second in
the heavy view, up to 5.8 ms each, **10.0 s of waiting** in total. That is the regular microstutter in the user's
frame time graph: every frame that takes a download stalls stage B for a GPU round trip.

Triggers (`ReadMemory`): a guest read fault on GPU-written memory, a guest write fault, the runtime's invalidation
hook, or a guest unmap (`Rasterizer::UnmapMemory` → `InvalidateMemory`). An unmap ends the contents, so reading the
GPU data back is wasted. **Fix D1** (`toggle bit 56` = 72057594037927936 restores the download): an unmap drops the
GPU-modified state and marks the range CPU-modified instead. The next build also counts downloads per cause and per
second ("Buffer downloads/s (GPU waits): read fault … write fault … invalidation … unmap …; unmaps discarded"). Test
T-D1: heavy view, live A/B of bit 56; if the downloads are not unmaps, the counts say which cause to fix next
(a read fault means the guest really reads GPU output: then wait only for the GPU work that wrote it, not `Finish`).

### T-D1b: the downloads are guest write faults (2026-10-19 17:49-17:53, launched by Claude with the user's go; build `057afc6`; log `data/t-d1b-unmap-discard.log`)

(First launch `t-d1-unmap-discard` exited silently at boot: S1, plan-baseline-issues.md.) "Buffer downloads/s":
**all write faults**, 25.8-27.4 a second, ~4 KiB each (0.1 MB/s), **~73 ms of GPU waits per second** (7% of the
time); read faults, invalidations and unmaps 0. So D1 (unmaps) never ran ("unmaps discarded 0.0"); the bit 56 A/B
(off 17:52:03-17:52:21) showed nothing, as the user saw ("a lot of little tiny spikes all of the time"). D1 stays
(correct, free). Heavy view slow frames as in T-SF1: median 9.9 ms, 2,780 draws, 49-51 **submissions per frame**,
~130 occlusion queries, ~495 passes ended, GPU tick wait 2.8 ms (89% of slow frames > 1 ms).

Mechanism: a shader writes a buffer (`ObtainBuffer(is_written)`, the only place that marks memory GPU-modified),
then guest code writes into the same page. The write fault downloads the GPU's data in that page's window (so the
bytes the guest does not overwrite keep the GPU's values when the page is uploaded again) and `Finish()` waits for
the whole GPU. Next build (`537d86e`): "Write-fault downloads: guest+0x… writing 0x… (64 KiB page): N/s" names the guest
code (Ghidra) and the memory. Then the fix depends on what it is: if the shader output there is never read again
(e.g. a ring the CPU refills), drop it like an unmap; if it is, wait only for the submission that wrote it instead
of `Finish()` (the GPU work recorded since then does not need to complete).

### T-D2: who writes into shader-written memory (2026-10-19 ~17:55-18:00, launched by Claude with the user's go; build `537d86e`; log `data/t-d2-fault-sites.log`)

"Write-fault downloads": nearly all at two host addresses, `0x7ff9b46de2bb` and `0x7ff9b46de4b3` (0x1f8 apart, in a
Windows system DLL: the CRT's `memcpy` / `memset`, which the runtime's `guest_memcpy` / `guest_memset` call), writing
six 64 KiB pages in turn (0x200d590000, 0x2012bf0000, 0x2015ba0000, 0x2033f80000, 0x2034850000, 0x2035e00000), ~1/s
each per site; a few from guest code (guest+0x20da4d0). So the game's libc copies write into memory a shader wrote
earlier (a pool reused, or a buffer the GPU and the CPU fill in turns).

**Fix D2** (`toggle bit 63` = 9223372036854775808 restores the fault path): the runtime keeps a bitmap of the pages a
shader wrote (set where `ObtainBuffer` marks a written binding GPU-modified, cleared where a download or an unmap
drops it). `guest_memcpy` / `memset` / `memmove` check the destination's bits (one load); a hit hands the bytes to
`BufferCache::PreciseCpuWrite`: they go into guest memory through the backing view (past the protection: no fault)
and are queued; the recording thread copies exactly those bytes into the arena before the next draw or dispatch
(`ProcessCpuWrites`, next to each `PopPendingOperations`). The page stays GPU-modified, so the shader's other data
in it is kept, and no download or GPU wait happens. Ordering: a download applies the queue first and holds the queue
lock until it has written guest memory, and a write is queued before it goes into guest memory, so neither can
overwrite the other's newer bytes. The idea follows the Bloodborne port's `NotePreciseUpload`, which learns of the
write afterwards (it runs without page protection); here it has to come before the write. Frame stats: "precise
CPU writes N (MB)". Test T-D2b: heavy view, live A/B of bit 63; watch for broken effects (wrong data in the GPU copy).

### T-D2b: D2 result (2026-10-19 18:02-18:13, launched by Claude with the user's go; build `1bc2dda`; log `data/t-d2b-precise-writes.log`)

Synchronous buffer downloads **0** for the whole run (write faults 0.0/s, was ~27/s); ~130-200 precise CPU writes a
second (1.4-1.7 MB/s). Heavy long-distance view (2,800-3,000 draws/frame), T-D1b → T-D2b: FPS 114-121 → 119-127,
median 7.7-8.2 → 7.9-8.3 ms, **stddev 1.1-1.5 → 0.34-0.68 ms, p99 10.9-13.0 → 8.8-9.8 ms**; light views stddev down to
0.08 ms. The user: "The 1% lows are much more stable looking at the heavy long distance area, a significant
improvement. The frametime graph in general looks significantly better, even outside of that area." No broken
visuals reported. **Kept, on by default.**

**Correction: the live toggles did not reach T-U1, T-D1b and T-D2b.** The runtime watches the toggle file only when
`GOW3_TOGGLE_FILE` is set; `run-game.ps1` did not set it (earlier runs passed it by `-Env`). So the bit 62 A/B in T-U1
and the bit 56 A/B in T-D1b changed nothing (the "about the same" verdicts compare identical builds; for bit 62 the
targeted waits skip ~1 wait a frame, for bit 56 D1 never ran, so neither conclusion changes), and the bit 63 A/B
attempted at 18:12:34 in T-D2b did not happen (precise writes kept counting). `run-game.ps1` now always sets the
file and resets it to 0 at each launch. The D2 comparison above is across runs, same spot.

**Correction 2: the 4K boot patch was missing from T-B1 to T-D2b.** The user (after T-D2b): "Performance and
micro-stutter in general are VASTLY improved. The heavy area is where it's the worst, and even that's fairly
acceptable right now. Though it appears we broke our 4k patch that fixes button inputs on menus somehow." Not the
code: the runs up to T-L1 passed `GOW3_UE4_BOOT_4K=1` by `-Env` (as `launcher.cmd` does); from T-B1 the launches
did not, so the logs show `Patches: ... ['Native 4K framebuffer pool (512 MB)']` without '4K display metrics at boot'
and I1 came back. `run-game.ps1` now sets it by default. Comparisons within T-B1 … T-D2b (T-D1b vs T-D2b for D2) are
like for like; comparisons of those runs against T-L1 and earlier mix the two boot modes.

### T-D2c: D2 live A/B with the toggle file and the 4K boot (2026-10-19 18:46-18:5x, launched by Claude with the user's go; build `8779190`; log `data/t-d2c-precise-ab.log`)

First run with `run-game.ps1` setting the toggle file (`mask=0` at start, `mask=9223372036854775808` at the switch:
the toggle took) and the 4K boot (`'4K display metrics at boot'` in the patch line). D2 off 18:53:07, on 18:54:43,
heavy view (~2,950 draws/frame).

| heavy view | D2 on (18:52:43-18:53:08) | D2 off (18:53:18-18:53:33) | D2 on (18:54:48-18:55:03) |
|---|---|---|---|
| FPS | 121-127 | 124-127 | 126-129 |
| stddev | 0.38-1.10 ms | 0.47-0.68 ms | 0.38-0.95 ms |
| write-fault downloads | 0-10/s (D2 on: direct guest writes) | 26.5/s at the switch, then 2-4/s | 0-3/s |

The user: off "was significantly worse when you first switched, but got a bit better after a few seconds"; on again
"much flatter … that's for sure, and there's no stutters while panning. **D2 definitely stays in.**"

Read: with D2 on, pages stay GPU-modified (D2 never clears that state), so switching off makes them all fault at once
(the burst the user saw). With the 4K boot the libc writes into shader-written pages are rarer than in T-D1b (no 4K
boot, ~27/s): 2-4/s remain with D2 off once the burst is over. With D2 on, **guest code writing directly** (not libc)
into the same pages, `guest+0x68e109` / `guest+0x68e149` / `guest+0x20da4d0` / `guest+0xba9a49` into page
0x2049ae0000 (beside the RHI query code at 0x689c10-0x689ed0), faults and downloads 5-10/s, more than with D2 off,
because the GPU-modified state D2 keeps covers bytes the CPU has already rewritten. **Refinement D2b:** once
`ProcessCpuWrites` has copied the CPU's bytes into the arena, both copies agree on them: subtract them from
`gpu_modified_ranges` (and clear the bitmap bits of pages left with none). A later direct write there finds nothing to
download, and `DownloadMemory` returns before `Finish()` (it does when it has no range). Then look at what
guest+0x68e109 writes (Ghidra) together with the occlusion work.

**T-D2c, after the A/B:** the user: "It seems to have 'settled' after being on for a bit, but then some frametime spikes
showed back up". D2 was on throughout (`mask=0` from 18:54:43); from ~18:56 the direct-write downloads came back at
5-10/s and p99 rose to 10.2-11.5 ms. Ghidra (`DisasmAround.java 68e109`): guest+0x68e109 / 0x68e149 are the 32-byte and
16-byte `vmovups` store loops of an **inlined copy** in the game's own code (a size switch at 0x68e0bf: > 64 bytes
elsewhere, >= 32 and >= 16 here, then 4-byte steps), not a libc call: D2 cannot see it. **D2b built** (`buffer_cache.cpp`
`ProcessCpuWritesLocked`; `GOW3_PRECISE_WRITE_RELEASE=0` keeps the first D2 behaviour; every toggle bit is in use).
Limit: D2b removes the downloads D2 itself caused (bytes D2 already rewrote still marked GPU-only); a direct write
into bytes a shader wrote since is a real first write and still downloads, as with D2 off (2-4/s here). Removing those
needs the writer's range before it writes (no libc call to hook) or a download that waits only for the work that
wrote the page; next to look at with the occlusion work, since the writer sits beside the RHI query code.

### T-D2d: D2b result (2026-10-19 ~19:00-19:04, launched by Claude with the user's go; build `42a4943`; log `data/t-d2d-release.log`)

Heavy view (~2,785 draws/frame), the last 80 s: **write-fault downloads 0**, 127-130 FPS, median 7.6-7.8 ms, **stddev
0.32-0.48 ms, p99 8.6-9.5 ms** (T-D2c, D2 only: 0.38-1.10 ms, p99 up to 11.5 ms with 5-10 downloads/s). Whole run:
downloads in 12 of 46 windows, all early, mean 2.0/s. The user: "Looks good. I think some of the initial spikes are
from the movie issue. The game has lots of little spikes when first loading in … It stops after a couple minutes. …
I've been in the heavy area for about a minute now, and the frametimes look great." The intro starts at 11.6 s
(AvPlayer trace) and decoded ~200 s in earlier runs: the movie fix is the next check for the early spikes.
**D2 + D2b kept.**

### T-O1: occlusion queries off (2026-10-19 ~19:20-19:26, launched by Claude with the user's go; build `42a4943`; log `data/t-o1-no-occlusion.log`)

`GOW3_UE4_CVARS='r.AllowOcclusionQueries=0'` (the log's cvar line has it; slow-frame lines: **0 occlusion queries**,
was ~130-160 a frame in the heavy view). Heavy view: ~2,635 draws/frame at 132-135 FPS, stddev 0.31-0.46 ms, p99
8.4-9.2 ms (a second spot: ~2,800 draws, 126-128 FPS); T-D2d (queries on): ~2,785 draws, 127-130 FPS, stddev
0.32-0.48, p99 8.6-9.5. ~150 fewer draws a frame (one bounding box per query) at the same draw rate (~350k draws/s
both): **~+5% from not drawing the query boxes**; no sign that the occlusion wait itself cost more. The user: "I don't
see any issues, nothing stands out to me, GPU usage seems about the same, maybe slightly higher.. but so are my 1%
lows and average FPS." Made the default of `run-game.ps1` (an O2 test passes `r.AllowOcclusionQueries=1`).

**Origin of the synthetic answer** (asked by the user): not MediEvil- or God of War-specific. shadPS4's own
`liverpool.cpp` (current main) has the identical block (`ZpassDone` / `PixelPipeStatDump` → every render backend's
counter written with the valid bit and an ever-growing `pixel_counter`, no comment) and no real Vulkan query path. It
came into this repo with the root commit `6849d33` (deadinside, 2026-09-25, "Native Bloodborne loader with HLE runtime,
shadPS4 video core and performance work"), which this port shares with the Bloodborne port. No note in shadPS4, the
Bloodborne port or upstream explains it; the evident reasons: "visible" can never hide what should be drawn and never
leaves a game waiting. The remaining win is **O2, real occlusion results**: the heavy view still draws every primitive
in the frustum, hidden or not; useful beyond MediEvil (shadPS4, Bloodborne), so worth offering upstream.

### O2: real occlusion query results (2026-10-19, `GOW3_OCCLUSION=1`, built, not run yet)

`vk_occlusion.{h,cpp}`. Each `ZPASS_DONE` (`PixelPipeStatDump`) goes to the recording thread in order with the draws
(`Rasterizer::OcclusionEvent` → `RunInOrder`) and ends a chain of Vulkan occlusion query **segments**: one is active
while a render pass is open (a `Scheduler::RenderPassHook` begins one after `beginRendering` and ends it before
`endRendering`; command buffers end outside passes), an event remembers how many segments ended before it. A
**completion thread** (`gow3:Occlusion`) waits on the timeline semaphore for the submission holding them, reads the
segments with `vkGetQueryPoolResults`, adds them up in order and writes each event's running total into the game's
memory through the backing view: the first depth block's counter gets the total, the others 0, all with the valid bit.
A begin event (16-byte aligned) clears its begin and end counters first, so an earlier use never reads as valid early.
Slots (16,384) are reset on the host after reading (`hostQueryReset`), so no reset is ever recorded; a segment that
finds no free slot is counted as 2^32 samples (that query reads visible, never wrongly hidden). Exact counts
(`occlusionQueryPrecise`, now enabled). Design after the Bloodborne port's `vk_occlusion.h` (0.5): there the GPU
writes the totals into guest memory itself (guest memory is GPU memory there); here the GPU works on a copy, so the
host writes them after the submission completes.

Risks: (1) **wrong culling** if our depth at query time differs from the PS4's (objects popping or missing); (2) the
game's render thread **waits** for results (`bWait`, `r.NumBufferedOcclusionQueries=1`: last frame's queries) until
the GPU has finished that frame's queries: if the pipeline is deep, the render thread waits longer than on PS4 (the R4a
lesson). Stats line every 5 s: "Occlusion queries: N events/s, N queries/s of which X% hidden; results written X ms
after the event (max); N segments missed".

Test T-O2: `-Env @{GOW3_OCCLUSION='1'; GOW3_UE4_CVARS='r.AllowOcclusionQueries=1'}`, heavy view and the far views:
draws per frame against T-O1 / T-D2d, FPS, slow frames, the hidden share and the latency; the user watches for popping.

**T-O2, first launch (2026-10-19 19:43-19:46, launched by Claude with the user's go; build `11eba14`; log
`data/t-o2-occlusion.log`): hang after the intro skip, before O2 ran.** The user: "it stalled after the menu movie
skip". The log stops at 19:44:37 in the menus (5 draws a frame, 0 occlusion events: `Rasterizer::OcclusionEvent` was
never reached, no `gow3:Occlusion` thread). Thread stacks taken with `cdb -pv` (noninvasive) at 19:46, saved as
[data/t-o2-hang-stacks.txt](../data/t-o2-hang-stacks.txt): the port's GPU threads idle (stage A and `gow3:VkRecorder` on
their work condition variables, `gow3:DrawRec` on its atomic wait); the game's main thread, `RHIThread` and
`SubmitGPUComman` in `pthread_cond_wait`, `RenderThread 1` in `pthread_mutex_lock`: a lock-up among the game's
threads. Differences from the last good runs: `r.AllowOcclusionQueries=1` (the default of every run before T-O1) and
`occlusionQueryPrecise` enabled on the device. One occurrence: relaunch; if it repeats, separate the two (queries on
without O2, then O2 without precise counts).

### T-O2b: O2 runs (2026-10-19 19:47-19:52, launched by Claude with the user's go; build `11eba14`; log `data/t-o2b-occlusion.log`)

Relaunch of T-O2: no hang this time (the user: "Looks like it survived this time"). O2 works: up to ~23,000 events /
~11,600 queries a second, **39-63% of queries hidden** (the last windows 62-63%), results written 7-9 ms after the
event on average, 0 segments missed. The busiest windows: ~1,630-1,700 draws a frame (the heavy view had ~2,800 with
every query visible; whether these windows are the same spot is to be confirmed with the user), but **86-89 FPS**,
p99 12.6-16.4 ms. Why: the game's render thread waits for last frame's results (`bWait`,
`r.NumBufferedOcclusionQueries=1`), which land ~8 ms after the event (the GPU finishing that frame plus the completion
thread): stage A idle 53%, stage B busy only 40-46% (was ~90%), GPU tick waits ~0. The R4a cost, now with a reason.
Next: T-O2c with `r.NumBufferedOcclusionQueries=2` (results two frames old, long written by then; culling one frame
later). If that is not enough: shorten the latency (submission boundaries, the completion thread's wake-up).

### T-O2c: two-frame-old queries (2026-10-19 19:55-19:59, launched by Claude with the user's go; build `11eba14`; log `data/t-o2c-buffered2.log`)

`r.NumBufferedOcclusionQueries=2`. Heavy view: **1,450-1,660 draws a frame (was ~2,635-2,800), 168-192 FPS (T-O1:
126-135), median 5.2-5.8 ms (7.4-7.9)**, but p99 8.5-9.8 ms (8.4-9.2) and stddev 0.94-1.28 ms (0.31-0.46): the
average up ~40%, the lows about where they were, so relatively much worse. 63-68% of queries hidden, ~27,500 queries a
second, results 7.9-8.5 ms after the event on average (max 11.5-13.9 ms), 0 segments missed. Slow frames: stage B
73% busy with no waits of its own (samples 77%): starved, the render thread still waits when a result is later than
two frames (~11 ms at 5.5 ms a frame). The user: "framerates are much much higher, but the 1% lows are slightly worse
in the heavy area, probably 15-20%"; no pop-in noticed (T-O2b and T-O2c); menus and intro fine.

The user asked whether the results could go straight to memory the CPU reads (the shared / ReBAR memory) instead of
being copied. The copy itself is microseconds (eight u64 per event, one `vkGetQueryPoolResults`); a CPU-visible
buffer would still need copying into the game's memory. What would remove our step is the GPU writing into the game's
memory itself (as in the Bloodborne port, whose guest memory is GPU memory): importing the result pages
(`VK_EXT_external_memory_host`), unknown for our section-backed views. Measure first: the stats line now splits the
latency into event → submitted → GPU done (as seen) → written (build `1daae1a`). Next run: that, plus
`r.NumBufferedOcclusionQueries=3` (results three frames, ~16 ms, to arrive).

### T-O2d: three-frame-old queries, latency split (2026-10-19 20:04-20:09, launched by Claude with the user's go; build `1daae1a`; log `data/t-o2d-buffered3.log`)

`r.NumBufferedOcclusionQueries=3`. Heavy view: **~1,570 draws a frame, 188-203 FPS, median 4.7-5.0 ms, p99 7.7-8.75 ms**
(best yet; T-O1 8.4-9.2, T-O2c 8.5-9.8), stddev 0.65-0.96 ms, 20-60 frames over 1.5x median per 5 s, runs of two
~16.5 ms frames, occasional runs of 6 (49-53 ms). 67-68% of queries hidden. The user: "Avg FPS went even higher in
the heavy area (close to 200), 1% lows range anywhere from 75 to 135, lots of large spikes. So they're going lower
than they used to at times, and they're unsteady, but we are able to get bursts of very high 1% lows."

**Latency split** (average per event): event → submitted **2.6-3.0 ms**, submitted → GPU done **4.8 ms**, done → written
**0.00 ms**. So the user's direct-write idea would save nothing: the time is before the result exists. Max 13-16 ms
against three frames of ~4.8 ms (~14.4 ms): results still arrive late at times, and the higher the frame rate the less
time a fixed number of buffered frames covers.

Slow frames (3,835) vs samples: stage B 63% vs 89% busy; 23% of slow frames wait on GPU ticks > 1 ms. Waits:
`vk_presenter.cpp:553` ~19% of the time (the presenter waiting for the GPU, one frame queued: the GPU is now a limit at
~200 FPS in 4K); `buffer_cache.cpp:288` (`DownloadMemory` → `Finish`) 13-18/s, ~6%, up to 7.7 ms: write-fault
downloads from the game's direct writers (guest+0x20da4d0, 0x68e109, 0x68e149, 0xba9a49) into one page
(0x204c980000), the class D2b does not cover (genuine first writes after a shader write).

Next: **O3** submit the recorded queries sooner (the 2.6-3.0 ms before submission); **D3** a write-fault download waits
only for the submission that last wrote the range, not `Finish()` (the shader wrote those pages earlier in the frame,
usually in a batch the GPU has finished: often no wait at all).

### O3: submit the queries when their render pass ends (2026-10-19, built `b6dfc40`, not run yet)

A render pass that held occlusion events sets "submit wanted" when it ends (`OcclusionQueries::OnEndRendering`); the
recording thread makes the submission before its next draw or dispatch (`Rasterizer::BeforeRecord`, which also runs
the D2 queue). UE4 issues its queries in one batch, so ~1 extra submission a frame; stage B already submits when a
download's `Finish` runs there, and the submit callback (barriers, sparse arena binds) is not stage-specific.
`GOW3_OCCLUSION_SUBMIT=0` turns it off; the stats line counts "early submissions/s". Test T-O3: as T-O2d
(`r.NumBufferedOcclusionQueries=3`), expect "event → submitted" well under 2.6 ms, fewer starved slow frames.

### T-O3: a submission per query pass is too many (2026-10-19 20:21-20:25, launched by Claude with the user's go; build `2b4e699`; log `data/t-o3-early-submit.log`)

Results **2.08 ms after the event** on average (max ~4 ms; event → submitted 0.04 ms, → GPU done 2.04), 67-68% hidden,
but **~16,000 early submissions a second (~128 a frame)**: MediEvil draws each query box in its own render pass
(~10,000 `BeginRendering` pass changes a second), so every pass with an event asked for one. Each submission syncs the
Vulkan recorder and waits for host copies: stage B 95-98% busy (recorder waits 0.8-1.7 ms in slow frames), heavy view
**126-129 FPS, p99 13.7-14.1 ms, stddev ~2.1 ms**. The user: "the AVG and the 1% lows are about as bad as they've ever
been. Persistent oscillations on the frametime graph with a high amplitude." **Rate-limited** (`cdb43af`): a pass end
submits only when the oldest unsubmitted event is >= 1 ms old (`GOW3_OCCLUSION_SUBMIT_US`, default 1000, 0: off).
Expected: a few submissions a frame, results within ~3 ms. Test T-O3b, same settings.

### T-O3b: rate-limited O3 (2026-10-19 20:26-20:32, launched by Claude with the user's go; build `df29fe7`; log `data/t-o3b-rate-limited.log`)

~183 early submissions a second (~1 a frame); results **3.4 ms after the event** (max ~5 ms; event → submitted 1.3,
→ GPU done 2.1) in the heavy view, 5.5-5.8 ms (max 7.7, once 13) in a GPU-heavier stretch; 0 segments missed;
57-71% hidden. Heavy view: **181-185 FPS, p99 8.0-8.5 ms**, stddev 1.0-1.4 ms; write-fault downloads ~4/s. The user:
"Much better, but there's still a lot of lower amplitude less frequent spikes, sometimes the game will actually stall
for a solid second or two. … If I don't move the camera, 1% lows can sit between 110 and 140, with an average of
190. Panning the camera causes a lot of small stalls, and looking in certain directions can get a steady
oscillation."

- **The oscillation** (from 20:30:40): slow frames exactly every ~43 ms (~8 frames), each with ~1,840-1,930 draws and
  220-257 queries against ~1,560-1,600 draws and ~125-190 queries in the others, stage B ~95% busy: a periodic batch
  of ~250 extra draws, CPU-bound. Not in T-O1 or T-D2d (stddev 0.31-0.48): UE4's handling of hidden primitives now
  that it gets real answers (likely its grouped re-tests of occluded primitives: a group read visible draws all of
  them until each is tested again; UE4 knowledge, not verified in this binary). The binary's occlusion cvars are
  UE 4.21's (r.NumBufferedOcclusionQueries, r.HZBOcclusion, r.FramesToExpandNewlyOcclusionTestedBBoxes,
  r.ExpandNewlyOcclusionTestedBBoxesAmount, r.GFramesNotOcclusionTestedToExpandBBoxes, r.NeverOcclusionTestDistance,
  r.DownsampledOcclusionQueries, …).
- **Stalls:** 493 / 535 ms at 20:27:09 / :18: area loading (199 / 271 images registered, 376 / 260 MB of image
  uploads, compiles: the region-load item). **999.9 ms at 20:28:20**: stage B 0% busy, nothing uploaded, no waits of
  ours: the game produced no frame for a second. Not a missing occlusion result: every result in that stretch was
  written within 13 ms, and a missing one would block all later results (a permanent freeze, not one second).
  Unknown: `GOW3_WAIT_SITES=1` next run.

Next (T-O3c): `r.NumBufferedOcclusionQueries=2` (results now land within ~5 ms; two frames ~10.6 ms) + `GOW3_WAIT_SITES=1`.

### T-O3c: two-frame-old queries again, guest wait sites (2026-10-19 20:41-20:53, launched by Claude with the user's go; build `b6f9536`; log `data/t-o3c-buffered2.log`)

`r.NumBufferedOcclusionQueries=2`, `GOW3_WAIT_SITES=1`. **Heavy view, camera still: 205-221 FPS, median 4.5-4.7 ms, p99
5.4-6.0 ms, stddev 0.25-0.46 ms** (~1,400-1,520 draws a frame, 63-73% of queries hidden, results 3.3-4.4 ms after the
event): the best so far, and the 8-frame oscillation of T-O3b gone at this spot. No long stall. The user: "No long
stall, 0.1% lows looks a lot better, though there does appear to be a sort of 'judder' going on. It might be worth
enabling some sort of frame buffering, but it's clear something is still stalling out, there's a large delta on 1%
lows, and 0.1% lows are less than 50% of the average... But we're getting better." Then: "if I pan the camera at all
the lows tank."

- **Isolated long frames** (the 0.1% lows): e.g. 58.4 ms at 20:48:45, in the same window as an occlusion result that
  took **59.2 ms** (average 4.4): the game waited for an outlier. Which part of the latency blows up is not known yet
  (the stats give averages and one max).
- **Panning** (20:52:10-15: 183 FPS, p99 9.8 ms, 50 slow frames; still: 216-221 FPS, p99 5.6-6.0): every slow frame has
  **stage B 85-97% busy** with no waits of its own, 1,340-1,610 draws, 128-214 queries, host copies 0.5-1.0 ms a frame
  (still: ~0.4): the view changing brings draws and queries, and stage B, recording every draw at ~2 us, is the limit
  again. Not occlusion latency (3.3-4.3 ms throughout). The structural fix is the user's third item: stage B across
  threads.
- **Guest waits**: `usleep(0)` at **guest+0x689c89**, ~1.3 M calls/s, ~1.4 s per 5 s: the query-wait spin of "What the
  render thread waits for" (2026-10-18), or the same code waiting on GPU timestamp queries (state 2): to tell apart.

Next: (1) per-part maxima of the result latency (find the 59 ms outliers); (2) Ghidra: who spins at 0x689c89
(occlusion or timestamps); (3) the user's frame-buffering idea (`frames_queued=2`) for the judder, its own launch;
(4) the stage B multi-threading study.
