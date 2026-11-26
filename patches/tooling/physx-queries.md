---
id: physx-queries
title: GOW3_PHYSX_QUERY_STATS: PhysX scene queries and Blueprint AI path queries per frame, per thread and per caller (dev build)
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits: 37d2f76
files: src/physx_query_hook.h, src/runtime_physx_queries.c, src/runtime_physx_queries.h, src/probe.c, gpu/shadps4/core/libraries/videoout/video_out.cpp, gpu/shim/gow3gpu.cpp, gpu/shim/gow3_levels.cpp, gpu/CMakeLists.txt, tests/test_physx_queries.c, research/tools/physx_queries.py
symbols: medievil_physx_query_builds, medievil_physx_query_find, medievil_physx_build_entry_stub, install_physx_query_stats, runtime_physx_query_hit, runtime_physx_queries_wrap, runtime_physx_queries_flip, runtime_physx_queries_start, runtime_physx_queries_write, gow3_fname_text
switches: GOW3_PHYSX_QUERY_STATS, GOW3_PHYSX_QUERY_DEPTH
tests: physx-queries-test
docs: study-physics-ai-tick.md#11-where-physx-runs-ue-421-frame-ue-421, study-physics-ai-tick.md#22-decide-at-30-60-hz-move-every-frame, study-physics-ai-tick.md#open-questions, study-sv-hotspots.md#8-next-steps-ideas-each-launch-needs-the-users-go-one-change-per-launch
depends_on: dev-tools-build
related: wait-sites, mutex-holders, flip-trace, game-update-0102
checked:
---
## What it does

Counts for the Sleeping Village game-thread study (study-physics-ai-tick.md: sampling gave the queries' time, not
their number or callers). Dev build only, `GOW3_PHYSX_QUERY_STATS=1`:
- **Scene queries**: PhysX `ReadWriteLock::lockReader` (01.02 0x319c9c0, 01.00 0x3199c00; NpScene's read lock takes
  it once per outermost scene read = once per sweep / overlap / raycast). Its first 5 bytes jump to an entry stub that
  calls `runtime_physx_query_hit` with the return address and the caller's rbp, then replays them. The record is the
  guest frame-pointer chain, `GOW3_PHYSX_QUERY_DEPTH` frames (default 10, 1-12), as eboot image offsets.
- **AI path queries**: the Blueprint natives `FindPathToLocationSynchronously`, `FindPathToActorSynchronously`,
  `MoveToLocation`, `MoveToActor`, wrapped through their FNameNativePtrPair slots. The record is the calling
  Blueprint function, its owner class and the class of the object running it (FFrame Node / Object FNames), plus
  the native's time.
- Frames end at the guest's flip submit (`sceVideoOutSubmitEopFlip`, where the flip trace notes `submit`).
- At exit (game exit, window close, crash): `user/logs/physx-queries/physx-queries-<date-time>.csv` (one per run)
  and a run-log summary: calls per frame per kind (all threads / `main` = the game thread) and the top 20 callers.

CSV rows: `meta`, `thread` (index, tid, name, calls lost), `flip` (frame, ns since start, flip arg), `frame` (per
thread per frame: calls per kind), `key` (one per caller per thread: kind, totals, chain or Blueprint caller),
`count` (per second per key: calls, ns). `research/tools/physx_queries.py <csv> --from S --to S [--vs S S]`: calls
per frame per kind and thread class with p50 / p99 / max, the top callers, two windows side by side (calm vs fight),
`--issuer` (group by the first frame outside PhysX), `--depth` / `--skip`, `--timeline`. Frames are named from the
01.02 research data (`research-data/sv-hunt-20261125/analysis`: function starts, hand names, UClass virtuals,
source areas) and the image's native table (`exec LineTraceSingle` etc., both builds); `?` = a frame not right
after a call (a stale rbp link).

**How to run it**: the launcher's Advanced > Diagnostics > "Development build", and the line
`GOW3_PHYSX_QUERY_STATS=1` in `extra-env.txt` (the main session sets it up). The log shows `PhysX query stats: on
(game build ...)` at start and the summary at exit. Quit the game normally (or close the window).

## Invariants

- Release build: compiled out (`#if GOW3_DEV_TOOLS` around the install, the flip call, the exit calls, the FName
  export and the whole .c). Checked 2026-11-25: no `GOW3_PHYSX_QUERY*` / `PhysX query stats` / `physx-queries`
  string and no `physx_quer*` symbol in `out/medievil-runtime.exe`.
- Dev build, off: nothing is patched; the only cost is one load and branch per flip (`runtime_physx_queries_flip`).
- A build is hooked only if lockReader's 0x31 bytes (call displacements masked; the atomicIncrement call checked
  by target and bytes) and all four native slots (relocated exec pointer, name string, thunk prologue) match
  (`medievil_physx_query_find`; `physx-queries-test --images` checks both real images).
- The stub replays exactly `push rbp; mov rbp, rsp; push rbx` and keeps rdi..r9; the helper is System V. A change to
  lockReader's prologue in a new build must fail the signature check, never be replayed blind.
- The frame walk reads only `[caller rsp, stack top - 16)` of the thread's own stack (`GetCurrentThreadStackLimits`;
  Linux `pthread_getattr_np`, the guest main thread there gets no walk), strictly upwards, and stops at the first
  return address outside the image: it cannot fault. Frames past a function without a frame pointer can be skipped
  or stale.
- Hot path: no lock, no log line, no allocation after a thread's first query (a 0.7 MB table per querying thread,
  8,192 callers, 32 probes; overflow counted as `lost`). A frame change costs one clock read on that thread.
- Second buckets follow the flip timeline; queries made by workers for frame N count in whichever frame the flip
  counter shows then.
- The exit write stops counting first (later hits return) and is done once.

## Interactions

- wait-sites / mutex-holders: same idea (guest call sites, dev build), independent.
- flip-trace: both note the flip submit; a run can have both (the flip trace's file is separate).
- game-update-0102: the 01.00 / 01.02 tables follow its rule (every hook has a row per build, found by a masked
  search; here one match each).

## Evidence

- `physx-queries-test` (2026-11-25, dev tree): synthetic and real sites (image_0100.bin -> 01.00, image_0102.bin ->
  01.02), the stub on hand-made guest code (chain = return into mid, into outer), the walk's stack and image bounds,
  per-frame and per-thread rows, the native wrapper's FName key, write once: all passed. A counted call through the
  stub: 9.9-10.7 ns (one caller, hot caches). In game expect ~20-60 ns a query (10-frame walk, more callers, cache
  misses): at 500-2,000 queries a frame, ~0.01-0.1 ms of a 4.2 ms frame. Not run in the game yet.

## History and pitfalls

- The path natives are wrapped at their exec slots, not their impls: both A* impl callers and the MoveTo impl's one
  caller are these thunks (01.02 static call graph), and the slot gives the Blueprint caller's FFrame.
- lockReader has 153 call sites in 55 functions (PhysX and APEX internals too): read chains with `--issuer`.
