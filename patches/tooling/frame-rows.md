---
id: frame-rows
title: "Frame rows: the frame-stats counters as one row per flip, kept in memory and written at exit (no log lines while the game runs)"
digest: "GOW3_FRAME_ROWS=file (dev): a row per flip in memory, written at exit, no log lines; costs what frame stats cost; new periodic lines must test reports."
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: D
commits:
  - 31616a3
  - afafb06
files:
  - gpu/shim/gow3_frame_rows.h
  - gpu/shim/gow3_fault_rows.h
  - gpu/shadps4/video_core/buffer_cache/region_manager.h
  - gpu/shadps4/video_core/amdgpu/liverpool.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_draw_prep.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_occlusion.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_object_motion.cpp
  - gpu/shim/medievil_hzb.cpp
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - gpu/shim/gow3_toggles.h
  - gpu/shim/gow3gpu.cpp
  - gpu/shadps4/video_core/texture_cache/texture_cache.cpp
  - gpu/shadps4/video_core/texture_cache/texture_cache.h
  - gpu/shadps4/video_core/renderer_vulkan/vk_resource_pool.cpp
  - run.py
  - scripts/graphics_options.py
  - launcher/medievil_launcher.py
  - launcher/lang.py
  - research/tools/frame_rows.py
symbols:
  - Gow3FrameRows
  - FrameRowsTable
  - RecordFrameRow
  - kRowSources
  - FrameRowsWanted
  - TrackRecreates
  - images_unmap_freed
  - images_recreated
  - descriptor_pools_created
  - frame_rows_path
switches:
  - GOW3_FRAME_ROWS
  - GOW3_FRAME_STATS
tests:
  - tests/test_graphics_options.py
docs:
  - plan-gpu-profiling.md
related:
  - "[[flip-trace]]"
  - "[[perf-diag]]"
  - "[[writedata-probe]]"
checked:
---
## What it does

`GOW3_FRAME_ROWS=<file>` (dev builds; compiled out of release) turns the frame-stats counters on (as
`GOW3_FRAME_STATS=1` does) and records, at every flip, one row of what changed since the previous flip: time (ns
since the flip trace's start), flip_arg, frame time, draws, stage B busy time, waits (readback, GPU ticks, recorder,
host copies), compiles, images registered / freed by guest unmaps / created again within 30 s of such a free,
image and buffer upload KiB, time in residency, protection, image creation, refresh, staging, protection calls and
pages, faults, synchronous downloads, descriptor pools created, cache misses (`kRowSources` in driver.cpp), and with
`GOW3_SECTIONS=1` stage B's time by part. Rows stay in memory (`gow3_frame_rows.h`, the flip trace's method) and the
CSV is written once at exit: the window-close exit, atexit and the crash handler.

While it is on, the driver's 5 s "Frame stats" block and the "Stall:" lines print nothing. The launcher's
Diagnostics checkbox "Frame statistics" (development build) now sets `GOW3_FRAME_STATS=1`, and run.py adds
`GOW3_FRAME_ROWS=user/logs/frame-stats/frame-stats-<date-time>.csv` (newest 60 kept). `GOW3_FRAME_ROWS=0` in the
extra variables brings the 5 s reports back.

Companion tables beside it (`Gow3FrameRows::CreateCompanion`, same start and exit write): `-stageb.csv`, one
row per game frame where stage B reaches the flip (`SignalFlip`, liverpool.cpp: draws, dispatches, occlusion dumps,
pass ends, state / texture-set misses, uploads, stage B busy); `-hzb.csv`, one row per HZB results map
(`medievil_hzb_map`: outcome, age of the served copy, keys tested, hidden, read visible, flips, us). The frame-stats
rows are cut at the present and can hold zero or two game frames; per-frame questions use the stage B table.

Since afafb06 (2026-12-13, issue [[graveyard-static-jitter]]) two more companion tables, `gow3_fault_rows.h`: `-faults.csv`, every 8th write-protected page marked CPU-modified by a write fault (`RegionManager::CountWriteFaults`, the `tracker_faults` counter: page marks, not fault signals), time and page address; `-images.csv`, every image the texture cache registers or unregisters (address, size, dimensions, mips, layers, vk format, tiled). Lining the fault addresses up with the images tells texture data from buffers. Volume: ~1 MB of rows a second at 450k page marks a second (5.35 M rows in a 6-minute run).

Since 4253f1a (2026-12-13) a third, `-uploads.csv`: per game frame, per `ObtainBuffer` call site (file id * 100000 + line) and 16 MB address bin, the bytes `SynchronizeMemory` uploaded, the calls, the largest bound range, and of the pages sampled (1 in 8, FNV-1a over the backing view, `ReadBacking`, so the read cannot fault) how many were byte-identical to their previous upload. The hashing costs stage B time while frame rows are on: frame times of such a run are diagnostic only.

Since 92ecae3 (2026-12-13): `-uploads.csv` needs `GOW3_UPLOAD_ROWS=1` as well (its hashing is off in other frame-rows runs), and with `GOW3_SECTIONS=1` the `-stageb.csv` rows carry `s_<section>_us` columns, stage B's time by part (card [[sections]]) cut at the game frame. The row is written at the start of the flip, so that flip's own waits (`flip_signals`, `flip_present`) fall in the next row, as they do in `frame_us`; nested sections count in their parents too.
Read it with `py -3.14 research/tools/frame_rows.py <file> [--by stage_b_busy_us] [--from S --to S]`: the slowest
frames beside the medians, only the columns that grew.

## Why

The 5 s reports and per-slow-frame lines made frames of their own (perf-diag's report: a 7-9 ms frame every 5 s,
2026-12-12), so a diagnostic run could not show the stalls it was looking for. The flip trace stopped costing
anything measurable once it kept its rows in memory (2026-11-15); the user asked for the same method for the other
per-frame diagnostics. First use: the Sleeping Village panning clusters (stage B 8-18 ms per frame for a few frames:
UE4 streaming groups re-created, buffer invalidations, or descriptor pools).

## Invariants

- Nothing is written while the game runs; one row (8 bytes x ~50 columns) per flip in memory: ~100 MB an hour at
  240 FPS.
- The counters themselves cost what `GOW3_FRAME_STATS=1` costs (atomics and clock reads on hot paths): a dev
  diagnostic, not a performance measurement of its own. Judge FPS with the release build.
- Off (no variable): one static pointer test per flip; release: folded away.
- Every periodic report line keyed on the stats switch tests `Gow3Stats::reports` (GOW3_FRAME_STATS=1 without
  GOW3_FRAME_ROWS): the driver's 5 s block, PrintPipeStats (stage A), render state memo, texture helper, draw
  preparation, occlusion queries, object motion, HZB shadow / remap, the texture cache's collecting line. The
  first rows run (2026-12-12 04:55) still printed four of them (~1 line a second on stage A): a new periodic
  report must test `reports`, counting tests `enabled`.
- The recreate tracking (`unmapped_recently`) now expires by time (30 s) instead of by 5 s report count, also for
  `GOW3_TEXCACHE_STATS=1`.
- Rows are written by the flip's thread; stage B runs a frame or two behind, so line rows up by time with the flip
  trace / WPR rather than by flip_arg alone.

## Interactions

- perf-diag: its `GOW3_PERF_DIAG` report (`WaitDiagnostics::Report`, `ReportDownloadSites`) prints only from the
  driver's 5 s frame-stats block, which frame rows silence (`frame_stats` tests `!Gow3Stats::FrameRowsWanted()`,
  driver.cpp). Since the launcher's "Frame statistics" checkbox (`GOW3_FRAME_STATS=1`) makes run.py add
  `GOW3_FRAME_ROWS` (2026-12-12, `31616a3`), that report is not printed while frame rows are on; its tables still
  collect (`WaitDiagnostics::Enabled` reads only `GOW3_PERF_DIAG`). `GOW3_FRAME_ROWS=0` in the extra variables
  brings it back.

## Evidence

- 2026-12-12 04:55 run (dev build, Sleeping Village): 61,600 rows written at exit (`frame-stats-20261212-045538.csv`);
  `frame_rows.py` showed the 160-FPS dips there were stage B over budget with more draws, and bursts every 61 s
  with the GPU idle for submits (issue [[ue4-gc-61s]]). The user: "the new trace setup seemed to work well".
- 2026-12-12 05:20 run with `GOW3_SECTIONS=1`: 47 stage B part columns per row.
- 2026-12-12 06:03 run: the companion tables written too (`-stageb.csv` 120,152 rows, `-hzb.csv` 119,994 rows); the
  log had no periodic lines.

## History and pitfalls

- 2026-12-12 fix built (31616a3): the first run still printed four other periodic reports keyed on the stats switch
  (render state memo, texture helper, HZB shadow / remap; ~1 line a second on stage A): `Gow3Stats::reports` added
  and every periodic report gated on it; the 05:20 run showed "WriteData targets" every 5 s on stage B, gated too.
- 2026-12-12: companion tables `-stageb` (one row per game frame at stage B's flip, draws and time by render-target
  class) and `-hzb` (one row per HZB results map, age split into not queued / in flight).
- 2026-12-13 (found in the GPU-profiling skill audit): with frame rows on, the driver's 5 s block is off, and with it
  the `GOW3_PERF_DIAG` report (Interactions; card [[perf-diag]]). Proposed: move perf-diag to rows too.

## Next

- Move the other periodic reports (perf-diag's 5 s report, `GOW3_SLOW_FRAMES`, texture cache stats) to tables of
  their own.
