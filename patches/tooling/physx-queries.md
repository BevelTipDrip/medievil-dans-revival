---
id: physx-queries
title: "GOW3_PHYSX_QUERY_STATS: PhysX scene queries (count + time), Blueprint natives (AI paths, sound posts, emitter / decal spawns) and CPU per thread, per frame / thread / caller (dev build)"
digest: Dev build, GOW3_PHYSX_QUERY_STATS=1, CSV at a normal quit; hooks only if all byte checks pass; stubs replay bytes exactly; unlock hook before lock hook.
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - 37d2f76
  - ddaa3d9
files:
  - src/physx_query_hook.h
  - src/runtime_physx_queries.c
  - src/runtime_physx_queries.h
  - src/probe.c
  - src/runtime_thread.c
  - gpu/shadps4/core/libraries/videoout/video_out.cpp
  - gpu/shim/gow3gpu.cpp
  - gpu/shim/gow3_levels.cpp
  - gpu/CMakeLists.txt
  - tests/test_physx_queries.c
  - research/tools/physx_queries.py
symbols:
  - medievil_physx_query_builds
  - medievil_physx_natives
  - medievil_physx_query_find
  - medievil_physx_unlock_reader_match
  - medievil_physx_build_entry_stub
  - install_physx_query_stats
  - runtime_physx_query_hit
  - runtime_physx_query_unlock
  - runtime_physx_queries_wrap
  - runtime_physx_queries_flip
  - runtime_physx_queries_tick
  - runtime_physx_queries_thread_name
  - runtime_physx_queries_start
  - runtime_physx_queries_write
  - cpu_thread_attach
  - detail_frames
  - gow3_fname_text
  - note_guest_name
switches:
  - GOW3_PHYSX_QUERY_STATS
  - GOW3_PHYSX_QUERY_DEPTH
tests:
  - physx-queries-test
docs:
  - study-physics-ai-tick.md#11-where-physx-runs-ue-421-frame-ue-421
  - study-physics-ai-tick.md#22-decide-at-30-60-hz-move-every-frame
  - study-physics-ai-tick.md#open-questions
  - study-sv-hotspots.md#8-next-steps-ideas-each-launch-needs-the-users-go-one-change-per-launch
depends_on:
  - "[[dev-tools-build]]"
related:
  - "[[wait-sites]]"
  - "[[mutex-holders]]"
  - "[[flip-trace]]"
  - "[[game-update-0102]]"
  - "[[pc-settings-entry]]"
  - "[[ak-reverb-gate]]"
checked:
---
## What it does

Dev build only, `GOW3_PHYSX_QUERY_STATS=1`: where the game thread's and the process's CPU time goes, per frame.
- **Scene queries**: PhysX `ReadWriteLock::lockReader` (01.02 0x319c9c0, 01.00 0x3199c00; once per outermost scene
  read) jumps to an entry stub, keyed by the guest frame-pointer chain (`GOW3_PHYSX_QUERY_DEPTH`, default 10, 1-12).
  `unlockReader` (01.02 0x319ca30, 01.00 0x3199c70) gets a stub too: per thread, outermost lock to matching unlock
  (depth counter, the scene mutex wait included; nested read locks count as calls, no time) = the query's time.
- **Blueprint natives** at their FNameNativePtrPair slots (34): the AI path natives (FindPathTo*Synchronously,
  MoveTo*), sound posts (UAkComponent PostAkEvent* / PostAssociatedAkEvent* / PostTrigger, UAkGameplayStatics
  PostEvent* / PostAndWaitForEndOfEvent / PostTrigger, the game's *WithMotion library, UGameplayStatics PlaySound* /
  SpawnSound*), SpawnEmitterAtLocation / Attached, SpawnDecalAtLocation / Attached. Key: calling Blueprint function,
  owner class, self class, the native; plus its time.
- **CPU per thread per second**: every thread (Windows: a TLS callback registers each thread that starts, a Toolhelp
  list at start the ones already running; QueryThreadCycleTime. Linux: /proc/self/task, thread CPU clocks), sampled
  by the window thread's event loop once a second, rows buffered. Guest threads by guest name, host by description.
- Frames end at the guest's flip submit. Times are rdtsc, scaled to ns at exit against the monotonic clock.
- At exit: `user/logs/physx-queries/physx-queries-<date-time>.csv` (CSV v2; rows `meta`, `thread`, `flip`, `frame`
  (calls per kind, query ns, native ns), `key`, `count`, `fkey` (game thread, per frame per caller: every 10th frame
  and the slowest 3% of each 2,000 frames plus the frame before), `cpu`) and a run-log summary.
- `research/tools/physx_queries.py <csv> --from S --to S [--vs S S]`: calls / query ms / native ms per frame, query
  ms by issuer group (audio, character movement, spring arm, Blueprint traces, foliage / particle / skeletal
  physics, other; 01.02 names), CPU ms/s per thread, and the slow-frame table (median vs slowest 1% / 0.1% frames:
  frame time, query calls / ms by group, events and their callers, CPU; `--lag`). Reads v1 files too.

**How to run it**: launcher Advanced > Diagnostics > "Development build", `GOW3_PHYSX_QUERY_STATS=1` in
`extra-env.txt`. Log: `PhysX query stats: on (game build ...)` at start, the summary at exit. Quit normally.

## Invariants

- Release build: compiled out (`#if GOW3_DEV_TOOLS`: the install, the flip and tick calls, the exit calls, the
  guest-name hook, the FName export, the whole .c with its TLS callback).
- Dev build, off: nothing is patched or registered; one load and branch per flip, per window-loop pass (~2 ms) and
  per guest thread start / rename.
- A build is hooked only if lockReader's 0x31 bytes, unlockReader's 12 (both atomic helpers checked by target and
  bytes) and all 34 native slots (relocated exec pointer, name string, `push rbp; mov rbp, rsp`) match
  (`physx-queries-test --images` checks both real images).
- The stubs replay exactly `push rbp; mov rbp, rsp; push rbx` / `mov rdi, [rdi]; add rdi, 8` and keep rdi..r9. The
  unlock hook is written before the lock hook (an open lock with no unlock hook would never close).
- A native slot may already hold a port wrapper (a pointer outside the image): the stats call it as the original.
  `install_pc_settings` must run before `install_physx_query_stats` (it checks for the game's thunk in its slot).
- Unlock pairing is per thread; an unlock at depth 0 is counted (`unmatched`), never subtracted.
- The frame walk reads only `[caller rsp, stack top - 16)` of its own stack and stops outside the image.
- Hot path: no lock, no log line, no allocation after a thread's first query (0.9 MB per querying thread, 8,192
  callers, 32 probes; overflow counted as `lost`; per-frame caller list 1,024, overflow `detail lost`).
- The exit write stops counting first, holds the CPU sampler's lock, and is done once.

## Interactions

- wait-sites / mutex-holders: same idea (guest call sites, dev build), independent.
- flip-trace: both note the flip submit; separate files.
- game-update-0102: every site has a row per build, found by a masked search (one match each).
- pc-settings-entry wraps PostEventAtLocationWithMotion's slot first; the stats wrap its wrapper (the start line
  says `1 around an earlier port wrapper`), so the PC Settings row keeps working with the stats on.
- ak-reverb-gate: with `GOW3_AK_REVERB_GATE` on, its outcomes are kinds 8-10 (`ak_reverb_lookup`,
  `ak_reverb_skip_tick`, `ak_reverb_skip_time`; `runtime_physx_queries_count`, per frame, no caller key), so
  `meta,kinds` lists 11 kinds since 2026-11-26 (`physx_queries.py` reads the list; older files have 8).

## Evidence

- `physx-queries-test` (2026-11-26, dev tree): both real images matched (lockReader, unlockReader, 34 slots); the
  stubs on hand-made guest code (the unlock's replayed bytes decrement the counter); a 3 ms outer lock with a nested
  lock inside: outer chain >= 3 ms, nested chain 1 call, 0 ns; an extra unlock counted unmatched; native wrappers by
  index (MoveToLocation, PostEventAtLocation 3 x 0.5 ms = 1.50 ms); per-frame and fkey rows; a thread started after
  the stats, named like a guest thread, 400 ms busy: CPU row 398 ms (QueryThreadCycleTime is TSC ticks); passed.
  Counted lock + unlock pair: 20-23 ns vs 4.6 ns unhooked (hot caches, depth 2). In game expect ~40-90 ns a query
  pair: at 800-1,300 queries a frame ~0.05-0.12 ms of the game thread; the CPU sample ~0.1 ms a second on the
  window thread. Not run in the game yet.
- Run 2026-11-25 23:47 (v1, counts only): ~90% of the game thread's ~820 queries a frame come from AkComponent
  sound occlusion (0x5337c2 -> 0x51e716 -> 0x524f25 -> 0x27fe3b0).

## History and pitfalls

- The path natives are wrapped at their exec slots, not their impls: the slot gives the Blueprint caller's FFrame.
  Static call graph (01.02): SpawnDecal*, SpawnEmitterAttached, UAkGameplayStatics PostEventAtLocation and
  UAkComponent PostAkEvent impls are called only from their thunks (and the *WithMotion impls, themselves
  thunk-only); SpawnEmitterAtLocation's impl has one C++ caller (0x2309d) not counted. Posts from C++ straight to
  FAkAudioDevice (AkComponent auto-post, C++ anim notifies) do not pass a native and are not counted.
- lockReader has 153 call sites in 55 functions (PhysX and APEX too): read chains with `--issuer` / `--groups`.
