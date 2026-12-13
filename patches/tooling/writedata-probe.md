---
id: writedata-probe
title: "WRITE_DATA wait probe: a stage B wait over 2 ms logged with which wait held it, what was pending and the thread that ended it"
digest: "GOW3_WRITEDATA_PROBE=1 (dev build): one line per WRITE_DATA wait over 2 ms, naming the thread that ended it; off: one static bool read; built, not run."
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: D
commits: []
files:
  - gpu/shadps4/video_core/amdgpu/liverpool.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_scheduler.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_scheduler.h
  - gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.h
symbols:
  - WriteDataProbe
  - LastSignalThread
  - PendingCopiesAndSignals
  - probe_last_signal_thread
switches:
  - GOW3_WRITEDATA_PROBE
tests: []
docs:
  - plan-gpu-profiling.md
related:
  - "[[perf-diag]]"
  - "[[vk-validation-report]]"
  - "[[frame-stats-lines]]"
checked:
---
## What it does

`GOW3_WRITEDATA_PROBE=1` (dev builds; compiled out of release): `RunWriteData` times its two waits, host copies
(`WaitHostCopiesFor`) and deferred signals (`WaitDeferredSignals`); a total over 2 ms prints one line: both times,
the local wall time to the millisecond (to find it in a WPR capture), the target address and size, the copies and
deferred signals pending when the wait started, and the thread (OS id and name) that completed the last deferred
signal (recorded in `SignalAfterHostCopies`' completion while the probe is on).

## Invariants

- Event only: nothing is printed unless a wait exceeds 2 ms; off, one static bool read per WRITE_DATA.
- The pending counts are the recording thread's view (stage B runs WRITE_DATA there).

## Interactions

- frame-stats-lines' "WriteData targets" (`NoteWriteData`, `d67ac70`) sums the same waits per target every 5 s:
  with `GOW3_FRAME_STATS=1`, on gpu-profiling only without `GOW3_FRAME_ROWS` (`Gow3Stats::reports`, `31616a3`).

## History and pitfalls

- 2026-12-11: WPR (gy-spikes-20261211-170417, ETW 125.27 s): an isolated 12 ms frame was stage B asleep 9.2 ms in a
  WRITE_DATA wait, the GPU given no work for 11.95 ms, the waker a thread polling in 1 ms timed waits with no stack
  samples (not a copy worker: those sleep on a condition variable); this probe names it.
- 2026-12-13: Interactions "perf-diag's 'WriteData targets' (with GOW3_FRAME_STATS)" corrected to
  frame-stats-lines' `NoteWriteData` (liverpool.cpp; `Gow3Stats::reports` since `31616a3`).

## Evidence

- Built 2026-12-11 17:23: not run yet.
