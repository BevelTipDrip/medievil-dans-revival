---
id: display-lock
title: Display lock: frames released a lead before a chosen vblank of the display's fitted refresh grid (GOW3_DISPLAY_LOCK)
area: present
status: experimental
platforms: windows
default_windows: off
default_deck: n/a
origin: ours
class: G
commits:
files: gpu/shim/gow3_display_grid.h, gpu/shadps4/core/libraries/videoout/driver.cpp, tests/test_graphics_settings.cpp, research/tools/lock_phase.py
symbols: Gow3DisplayGrid, Fit, VblankAtOrAfter, VblankClock, PrimaryOutput, advance_slot, lock_target_ns
switches: GOW3_DISPLAY_LOCK, GOW3_DISPLAY_LOCK_LEAD_US
tests: graphics-settings-test
docs: design-display-lock.md
depends_on: vsync-pace, precise-limiter
related: vblank-sync, frame-limit-parse, reflex
checked: 2026-12-02
---
## What it does

With an exact-refresh pace (vsync-pace's case, "Display refresh", half refresh) the precise limiter released each
frame one exact period after the last. That period is the display's refresh rounded up to whole microseconds (Reflex's
unit): 16,668 us against 16,667.5 at 59.997 Hz. The releases slid 0.5 us a frame against the vblanks, a refresh every
~9 minutes, and while they crossed a vblank edge the frames' jitter put presents either side of it: alternating long /
short frames for 10-15 s at about the same run time each launch (the user's RTSS screenshots, 2026-12-01 23:42-23:49:
0:04:52-0:05:07 in two sessions; a player's report by feel).

`GOW3_DISPLAY_LOCK=1` (ported from MGS2-Lab's Display Lock, design-display-lock.md):
- `VblankClock`: a time-critical thread (`gow3:Vblank`) timestamps every `IDXGIOutput::WaitForVBlank` of the primary
  monitor's output (`DisplayVblank::PrimaryOutput`), keeps 512 and refits the grid every 32 (`Gow3DisplayGrid::Fit`:
  vblank numbers, least squares, moved to the 5th percentile of the residuals). Log: "display lock: refresh grid
  59.9975 Hz (wake-up spread N us)"; none on irregular intervals (VRR): the exact period paces then.
- `advance_slot`: after each release, the vblank the frame reaches (the first at or after release + lead / 2) is noted
  (`lock_vblank` row); later than the target means a miss (log line, first 20 then powers of two). The next target is
  that vblank plus N refreshes (N = the exact period / the grid's period), and the next slot is the target less
  `GOW3_DISPLAY_LOCK_LEAD_US` (default 2000, 100-8000).
- With Reflex the interval goes to 0 ("Reflex interval 0 (the display lock paces)"): Reflex only sleeps.
- `GOW3_DISPLAY_LOCK=2`: the vblank thread and its `vblank` flip-trace rows only, slots as before (a baseline).

`research/tools/lock_phase.py <trace.csv>`: each present's time to the next fitted vblank per 15 s window, presents
within 0.5 ms of a vblank ("danger"), and the drift per minute.

## Invariants

- The vblank thread and the limiter share steady_clock (QueryPerformanceCounter on Windows).
- Windows only (`IDXGIOutput`); elsewhere `VblankClock::Create` returns null and nothing changes.
- The precise limiter's wait releases the frames (Reflex mode sets the precise switches too).

## Interactions

- vsync-pace: the exact period this replaces with the display's grid when a grid is fitted.
- vblank-sync: the rejected display-vblank tick (released on the vblank; FIFO's queue then braked in its own phase).
  Display lock releases a lead before the vblank instead.

## History and pitfalls

- 2026-12-02: written after issue #5's runs and the ~5 minute lag band. The user: buffering 1-2 frames should be fine
  when new frames are paced to the display; the queue's back-pressure then holds the game's starts to the same beat.
  MGS2's direct frame-start steering is left out of this first step.

## Evidence

- Built 2026-12-02 01:22 (release and dev); graphics-settings-test passes (the grid fit: period within 0.1 us with
  20-400 us wake-up jitter and missed wake-ups; irregular intervals give no grid). Not run yet.
