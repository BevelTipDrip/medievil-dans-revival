---
id: flip-sync
title: "Flip sync (GOW3_FLIP_SYNC): UE4's r.GTSyncType=2 keyed to the frames the runtime shows, at the paced period instead of a fixed 1/60 s"
digest: Off by default, not run, 01.02 only, needs r.GTSyncType=2; the wrapper runs the game's flip wait first and moves the 1/60 readers, never writing game text.
area: ue4
status: active
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits: []
files:
  - src/flip_sync_hook.h
  - src/runtime_flip_sync.c
  - src/runtime_flip_sync.h
  - src/probe.c
  - gpu/gow3gpu.h
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - gpu/CMakeLists.txt
  - tests/test_flip_sync.c
symbols:
  - medievil_flip_sync_builds
  - medievil_flip_sync_check
  - medievil_flip_sync_find
  - medievil_flip_sync_disp
  - medievil_flip_sync_build_stub
  - medievil_flip_sync_period
  - medievil_flip_sync_note
  - medievil_flip_sync_apply
  - install_flip_sync
  - runtime_flip_sync_wait
  - runtime_flip_sync_start
  - gow3gpu_last_shown
  - NoteShown
  - FlipSyncOn
switches:
  - GOW3_FLIP_SYNC
tests:
  - flip-sync-test
docs:
  - design-gtsync2-flip-sync.md
  - study-ue4-frame-sync-cvars.md
depends_on:
  - "[[display-lock]]"
  - "[[dt-bank]]"
related:
  - "[[reflex]]"
  - "[[vsync-pace]]"
  - "[[precise-limiter]]"
checked:
---
## What it does

UE 4.21's `r.GTSyncType=2` ("Low Input Latency Frame Syncing", PS4 / Xbox One) completes the game's end-of-frame fence
on a flip: `RHIFrameOffsetThread` (0xf97100) waits in the PS4 renderer's flip wait (0x69eaa0), sleeps until the
returned VBlankTime + 1/60 s - `rhi.SyncSlackMS` and publishes PresentIndex + 1; `RHIFrameFlipThread` (0xf87920)
completes the fences up to it (`PresentIndex <=`), or lets the next frame go after 1.02/60 s without a flip. Stock, it
reads our emulated flip / vblank reports (the 960 Hz tick, flips completed at present submit or earlier) and assumes
60 Hz.

With `GOW3_FLIP_SYNC=1`:
- `FPS4DynamicRHI::RHIWaitForFlip` (0x69ea80) is the wait's only caller; its `call rel32` (0x69ea90) goes to a 12-byte
  stub (`movabs rax, wrapper; jmp rax`). The host wrapper `runtime_flip_sync_wait` runs the game's wait unchanged (its
  event queue, timeout, the shutdown user event), then sets PresentIndex, FlipTime and VBlankTime to the frame we last
  showed: its flip argument (the game's `GRHIPresentCounter` at submit, 0x5605d90) and when it reaches the screen in the
  guest's process-time seconds (`gow3gpu_last_shown`).
- "Shown" (driver.cpp `NoteShown`): display lock's target vblank, noted at release, when it locks; else when our present
  returned (under VRR the scan-out starts about then [inferred]; with Fifo on a fixed display without display lock it is
  early by the swapchain queue).
- The three `vmulsd xmm, xmm0, [rip + constant]` reading 1/60 (0xf9719a, 0xf971cd) and 1.02/60 (0xf879e9) get their
  displacement moved to two doubles in a host page; the wrapper sets them to P and 1.02 P: P = `gow3gpu_paced_period_s`
  (display lock's fitted period, the limiter's, Reflex's interval), else the recent interval between shown frames, else
  1/60; kept within 1 .. 100 ms.
- `rhi.SyncSlackMS` (default 10) stays a cvar: set it below P through `GOW3_UE4_CVARS` (e.g. 2 at a 237 cap).

Log: "Flip sync: on (GOW3_FLIP_SYNC=1; game build 01.02; ...; r.GTSyncType=2 set)" or "no effect on the game without
r.GTSyncType=2", "off" / "unavailable" with the reason; "Flip sync: frame period X ms (was Y ...)" on each change
(first 20, then powers of two).

## Invariants

- The site table is checked byte for byte before patching (the call bytes and rel32 target, the wait's 20-byte prologue,
  the three readers' opcodes and displacements, the constants' values 1/60 and 0.017); any difference leaves the game
  unpatched with the reason logged. 01.02 only.
- The game's text keeps read + execute only: the constants are not written; only the three displacements and the
  call's rel32 change at load.
- The wrapper calls the game's wait first and changes only its result; it is called on the offset thread only, as often
  as the stock wait returns (each flip and vblank event: up to the vblank tick rate). Cost: one mutex-guarded read of
  two values, a few double operations.
- Off (default): nothing patched; the GPU side tests one constant per frame and stores nothing.
- A frame replaced before it was shown (Mailbox) is not reported; the next shown frame's higher argument completes its
  fence (`PresentIndex <=` in the flip thread).
- Only `r.GTSyncType=2` uses the reports (modes 0 and 1 do not register flip fences); the threads run in every mode.

## Interactions

- display-lock: supplies the shown time (its target vblank) and P on a fixed display.
- dt-bank: reads the same P; unaffected.
- reflex: both decide when the game frame starts; first tests with Reflex off. Mode 2 replaces Reflex's pacing, not
  stacking on it.
- `r.OneFrameThreadLag` 1 (default): the game thread waits for the previous frame's fence.

## History and pitfalls

- 2026-12-03: design after the user asked how mode 2 could work above 60 Hz (design-gtsync2-flip-sync.md). Static
  checks: the flip threads' clock (`FPlatformTime::Seconds`, sceKernelGetProcessTimeCounter) is the runtime's
  process-time clock that `sceKernelGetProcessTime` also counts from; the renderer's flip argument is
  `GRHIPresentCounter` (the fences' `GRHIPresentCounter - 1` readers 0xfadeac, 0xfb884c); dropped flips complete
  through `<=`. The constants are in read + execute text: moved the readers instead of writing them.

## Evidence

- Fix built 2026-12-03 15:28 (release): flip-sync-test passes (period, shown average, the details rewrite, stub and
  displacement bytes, the 01.02 site table and the readers moved on out/eboot.elf). Not run yet. Plan: fixed 60 Hz,
  VSync on, display lock 1, Reflex off, `r.GTSyncType=2` without this switch (the stock path), then with it; then the
  237 cap under G-Sync with `rhi.SyncSlackMS` below the frame time.
