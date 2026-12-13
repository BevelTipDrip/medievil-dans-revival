Part of [fix-inventory](../fix-inventory.md) · section 09

## 8. Derived and inherited

### From the Bloodborne port (credited in the commits)

Listed in their sections above: L5 (0.3, `4d4d208`), D3 (0.3), GPU write twins (0.4), bulk descriptor copy (0.3), the
idea of D2 (`NotePreciseUpload`). Also:

| Fix | What it does | Evidence | Commits · files | Switch (default) | Class |
|---|---|---|---|---|---|
| B1 targeted `WRITE_DATA` waits | deferred host-copy sources noted in a 64 KiB-granule table; a `WRITE_DATA` waits only when a copy may still read its range (W2 reuses the table) | T-B1: 1 of ~115-123 waits a frame skipped; no gain of its own | `a2a81fe` · `vk_scheduler.cpp/.h`, `amdgpu/liverpool.cpp`, `buffer_cache.cpp` | toggle bit 62 | G · Bloodborne (#1 of its list, `daa7165`) |
| `GOW3_SECTIONS` | stage B time per packet by part (rdtsc scopes) | the tool behind T-S1, T-HZ4g, N-8, N-28-N-31 | `c4bf2dc` and later | `GOW3_SECTIONS=1` | G (diagnostic) · Bloodborne `BB_SECTIONS` |

### From upstream MediEvil 1.3.3-1.3.8 (bc160201983 and contributors), merged into `lab`

1.3.3-1.3.5 merged on `merge-1.3.5` (`b7b78fb`), 1.3.6-1.3.8 on `merge-1.3.8` (`e308c4c`), both in `lab` since
2026-10-30. Merge test (plan-work-queue.md item 1, N-27): no regression against the pre-merge `lab` (heavy normal frames
4.45-4.48 vs 4.55 ms; fight 1% low 103 vs 99-105); upstream's host switches off made single-frame stalls more frequent
(5.3/min vs 2.8/min at the cap), so they stay on.

| Fix | Ver. / credit | Switch (default) | Class |
|---|---|---|---|
| `SyncWithDrawRecorder` (level 3 crash on NVIDIA: stage A recording while stage B had queued draws); `RecordData` waits before copying so data and command share a chunk | 1.3.4 / 1.3.5 | `GOW3_RECORD_DATA_FIX=0` (the 1.3.4 order) | G (complements L5) |
| Volume 2D-array views (= our V3) and exact `ClearVolumeSlices`; without `VK_EXT_image_2d_view_of_3d` (AMD Polaris crash #18) 2D views of 3D stay attachment-only | 1.3.4 / 1.3.5 | `GOW3_VOLUME_VIEWS=0`, `GOW3_NO_2D_VIEW_OF_3D=1` (test) | G |
| Texture GC limits from the driver's memory budget; slot reallocation use-after-free fixes; deferred sampler destruction; stencil proxy check | 1.3.4, from the Uncharted port | none | G |
| VSync frame-limit rule (#3): VSync on and limit >= refresh - 1 leaves the cap to VSync | 1.3.3 | none (applied before Reflex in `driver.cpp`) | G |
| 7.1 -> stereo downmix on stereo devices (#14); every controller merged, background pad events, stick range (#25, #36) | 1.3.4, 1.3.6 | `GOW3_STICK_RANGE` | G |
| F12 PNG screenshots (Shift+F12 raw dump) | 1.3.3 | key | G |
| Safe GPU mode for older AMD drivers (no maintenance5/8, feedback loops, 2D-of-3D); GPU / driver / feature log line; crash reports list the barrier batch being recorded and mark destroyed images | 1.3.6 | `GOW3_VULKAN_COMPAT=1`, `GOW3_NO_MAINTENANCE5/8=1` | G |
| Frame analyzer crash on flatbuf ring bindings (address 0 passed `IsValidGpuMapping`) | PR #28, Porticus | none | G |
| At most 128 image barriers per call (AMD's older driver crashed at 3,696) | 1.3.8 (#45, #49) | none | G |
| Hitch work: 1 ms timer, no power throttling, a spare GPU memory block per memory type, pageable video memory, futex condition variables, merged barrier ranges (gap 64), opt-in layer-range barrier merging; upstream: worst frame on 4 cores 31-32 -> 18 ms | 1.3.8 (#20), from the Uncharted port | `GOW3_TIMER_RES`, `GOW3_POWER_THROTTLE`, `GOW3_SPARE_IMAGE_BLOCK`, `GOW3_PAGEABLE_MEMORY`, `GOW3_FUTEX_COND`, `GOW3_TRACKER_MERGE_GAP` (64) all on; `GOW3_BARRIER_MERGE=1` opt-in | G |
| Linux build and AppImage | PR #13, nydal91 | build | G |
| 01.02 / EU support: per-version patch profiles, NpToolkit2 imports as logged no-ops, `r.SetRes` slot found per eboot, lowercase override pak name | PR #26 / #29 (Porticus), `1ae17cd`, 1.3.7-1.3.8 | per version | M |
| EU version, languages, voice language, AA option (`ue4_aa`), 60 FPS default, portable mode | 1.3.3-1.3.8 | launcher | M |

Ours kept over theirs: V3's view rule (attachment-only, no extension needed; theirs kept for other 3D views); I1's
boot at the output size with their live `r.SetRes` as the fallback; our GPU-profiler frame start (theirs would count
frames twice, study-upstream-commits.md H2); the one-time `engine_fps` reset to 60 left out.
