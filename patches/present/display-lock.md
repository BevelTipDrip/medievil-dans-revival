---
id: display-lock
title: "Display lock: frames released a lead before a chosen vblank of the display's fitted refresh grid (GOW3_DISPLAY_LOCK)"
digest: "Off by default, Windows only: release a lead before a vblank of the fitted grid, not a rounded period apart; the vblank thread and limiter share steady_clock."
area: present
status: active
platforms: windows
default_windows: off
default_deck: n/a
origin: ours
class: G
commits: []
files:
  - gpu/shim/gow3_display_grid.h
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - tests/test_graphics_settings.cpp
  - research/tools/lock_phase.py
symbols:
  - Gow3DisplayGrid
  - Fit
  - VblankAtOrAfter
  - VblankClock
  - PrimaryOutput
  - advance_slot
  - lock_target_ns
switches:
  - GOW3_DISPLAY_LOCK
  - GOW3_DISPLAY_LOCK_LEAD_US
tests:
  - graphics-settings-test
docs:
  - design-display-lock.md
depends_on:
  - "[[vsync-pace]]"
  - "[[precise-limiter]]"
related:
  - "[[vblank-sync]]"
  - "[[frame-limit-parse]]"
  - "[[reflex]]"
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

- **Run 2, verified (2026-12-02 02:17, GOW3_DISPLAY_LOCK=1, release 02:14 `70a67c8`, trace flip-trace-20261202-021708,
  VSync on, Precise, "Display refresh", fixed 60 Hz, 10 min):** log "refresh grid 60.0005 Hz (wake-up spread 69 us)";
  presents 1.89 / 1.93 / 1.94 ms (p5 / median / p95) before the next vblank in every 30 s window, drift +-0.00x ms a
  minute, 0-1 presents within 0.5 ms of a vblank per window (run 1: 565 + 501 at the crossing). 15 misses in 12,264
  frames: loading stalls (200-675 ms) and their catch-up frames, ~5 single frames a refresh late in 10 minutes. The
  user: no band in 10 minutes, organically or with the NVIDIA recorder / settings overlay (which set the band off at
  once in the baseline and only cleared by opening / closing it again); and the NVIDIA performance overlay no longer
  drops the 1% lows to 40-55 FPS: 60 in RTSS and NVIDIA's overlay, both open.
  The single late frames were deliberate disturbances (the user plugged in and unplugged a controller and opened the
  port's overlay): each cost one frame shown a refresh late, the next frame was back on its slot, no drift followed.
- Run 1 (2026-12-02 02:08, GOW3_DISPLAY_LOCK=2 baseline, release 01:21, trace flip-trace-20261202-020821, VSync on,
  Precise, "Display refresh", 4 min 05 s): the display's grid 59.9985 Hz (16.66707 ms; SDL said 59.997), wake-up
  intervals 16.667 ms p1-p99 16.629-16.706. The exact pace (16,668 us) is 0.93 us a frame long: the presents drifted
  -3.38 ms a minute (a refresh every ~4.9 min) and crossed the vblank edge at 120-150 s: 565 and 501 presents within
  0.5 ms of a vblank, 0 in every steady window (lock_phase.py). The first logged grid (59.8517 Hz, 3 ms spread) was
  bent by start-up's 183 / 220 ms gaps: since 02:14 a gap over 100 ms clears the history, a fit with a spread over
  15 % of the period is rejected, and the log notes rate changes over 0.01 Hz.
- Built 2026-12-02 01:22 (release and dev); graphics-settings-test passes (the grid fit: period within 0.1 us with
  20-400 us wake-up jitter and missed wake-ups; irregular intervals give no grid). Not run yet (overturned
  2026-12-02: runs 1 and 2 at 02:08 / 02:17 above; run 2 verified).
