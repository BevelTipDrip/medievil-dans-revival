---
id: signal-pause
title: "GOW3_SIGNAL_PAUSE_US: the recorder waits pause in user mode before they yield"
digest: "The pause only delays the yield loop: done() is still checked every turn and WaitAsync runs once before it; 0 below 12 threads; built 2026-12-14, not measured"
area: stage-b
status: active
platforms: all
default_windows: mixed
default_deck: off
origin: ours
class: G
commits:
  - 206e4e9a9b
files:
  - gpu/shim/gow3_signal_wait.h
  - gpu/shadps4/video_core/renderer_vulkan/vk_scheduler.cpp
symbols:
  - PauseNs
  - PauseUntil
  - WaitDeferredSignals
  - WaitHostCopies
switches:
  - GOW3_SIGNAL_PAUSE_US
tests: []
docs: []
depends_on:
  - "[[lineage-recorder-fences]]"
conflicts_with: []
supersedes: []
related:
  - "[[signal-sleep]]"
  - "[[recorder-lean]]"
  - "[[B1]]"
  - "[[stage-b-core]]"
checked: 2026-12-14
---
## What it does

Without `GOW3_SIGNAL_SLEEP` (the default), `Scheduler::WaitDeferredSignals` and `Scheduler::WaitHostCopies` waited
for the recorder in a `std::this_thread::yield` loop. They now call `Gow3SignalWait::PauseUntil(done, PauseNs)`
first: `__builtin_ia32_pause` turns for up to `GOW3_SIGNAL_PAUSE_US` (default 200 with 12 or more hardware
threads, else 0; clamped to 2000), and only then the old yield loop. `WaitDeferredSignals` calls
`Gow3Copy::WaitAsync` once before the pause and on every turn of the yield loop as before.

Purpose (issue [[graveyard-static-jitter]]): at the Graveyard static view stage B sat in the yield loop of the
WRITE_DATA wait for ~0.37 ms a frame in one capture (874 of its samples in 10 s), 2-3% of its time in the kernel
(`NtDelayExecution`, `KiSystemServiceUser`); a yield is also a point where Windows may move the thread.

## Invariants

- The pause changes how the thread waits, not what it waits for: `done()` is the same counter comparison, checked
  on every turn.
- 0 (the default below 12 hardware threads, the Deck) is the old loop exactly; a spin there takes time from guest
  threads (the same rule as `RecorderSpin`).
- The `GOW3_SIGNAL_SLEEP` path (`Gow3SignalWait::Wait`) is unchanged and has its own spin (`GOW3_SIGNAL_SPIN_US`).
- `PauseNs` reads the variable once (first call).

## Interactions

- signal-sleep (rejected): the sleeping variant of the same waits; this is the pause-only part without sleeps or
  wakes.
- recorder-lean: with a lean (sleeping) recorder the wait kicks it first (`KickRecording(true)`), as before.

## Evidence

- Built 2026-12-14 00:29 (release and dev). Not run.

## History and pitfalls

- Part of reducing kernel entries per frame after the 2026-12-13 captures (the larger part is write tracking
  without page protection for constantly rewritten pages, not built yet).
