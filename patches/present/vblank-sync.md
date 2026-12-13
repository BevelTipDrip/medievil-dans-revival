---
id: vblank-sync
title: Vblank tick locked to the display's vblank (GOW3_VBLANK_SYNC)
digest: "Rejected: under G-Sync the tick ties to its own presents (menu 1% low 1.7 FPS); at 60 Hz FIFO's queue still braked in its own phase; never use with one-clock."
area: present
status: rejected
platforms: windows
default_windows: off
default_deck: n/a
origin: ours
class: G
commits:
  - c32a18e770
files:
  - gpu/shadps4/core/libraries/videoout/driver.cpp
symbols:
  - DisplayVblank
  - display_vblank
  - WaitForVBlank
  - Gow3DisplayRefreshHz
switches:
  - GOW3_VBLANK_SYNC
tests:
  - T-V120
  - T-V120s
docs:
  - plan-stage-b-split/plan-stage-b-split-21-t-hz4-hzb-remap.md#t-v120-120-hz-tick-vsync-fifo-no-limiter-50-ue4_upscaleperformance-2026-10-23-launched-by-claude-with-the-users-go-f4ffc01-gow3_vblank_hz120-trace-flip-trace-8csv
  - fix-inventory/fix-inventory-11-tried-and-dropped.md
depends_on: []
related:
  - "[[precise-tick]]"
  - "[[one-clock]]"
  - "[[vrr-auto-limits]]"
checked: 2026-11-07
---
## What it does

`GOW3_VBLANK_SYNC=1`: `DisplayVblank::Create` finds the DXGI output of the primary monitor (the one whose refresh SDL
reports). The vblank loop in `PresentThread` then waits on `IDXGIOutput::WaitForVBlank` for every Nth display vblank
(N = round(refresh / tick Hz)) instead of on the PC clock. The aim was the T-V120 waves (12.5 / 4.17 ms frame pairs),
then read as a beat between a PC-clock tick and a fixed refresh. Windows only: on Linux, and without a matching output,
`Create` returns null and the PC clock paces. Off by default; the code stays behind the switch, out of the launcher
since T-F27.

## Invariants

- The `display_vblank` branch is checked first in the vblank loop, so it overrides the precise tick and one-clock.
  With one-clock on, `grid_tick` never advances and no frame is released (see one-clock).
- N assumes a fixed refresh. Under VRR, `WaitForVBlank` has no steady vblank to wait for: the display refreshes when
  a frame arrives, so the tick ties itself to its own presents.
- `display_vblank` is a function-local static: created once, never freed.
- Only the non-immediate path was run (T-V120s: no limiter). With a cap or Reflex each pass first waits on the PC
  clock until `tick_deadline` (now + tick period), then `Wait()` waits N more vblanks, so a tick would span one to
  two tick periods [code reading].

## Interactions

- precise-tick: the replacement for the T-V120 problem (a fixed-grid PC clock).
- one-clock: never combine with it (no releases).
- vrr-auto-limits: the VRR display behaviour that defeats this switch is also behind the half-refresh rule.

## Evidence

- Issue #5 run 5 (2026-12-01 22:47, trace flip-trace-20261201-224736, fixed 60 Hz, G-Sync off, VSync on / FIFO, cap
  off by issue #3's rule; log "tick on every 1 of the display's vblanks (60 Hz)"): the 6-frame cycle of run 4 (game
  frames 13.4 x4 / 18 / 34.6 / 5.7 ms) became a 2-frame one: game frames 12.6 / 20.8 ms, presents 26.0 / 7.3 ms,
  camera steps 23.6 / 14.4 (about +-25 % instead of 6 -> 40). Still uneven: FIFO's image queue blocks the present
  thread in its own phase, a second clock beside the vblank wait. The user: pacing changed, not the desired result.
  Not taken (the fixed-refresh run the History section asked for).
- T-V120s (`c32a18e`, G-Sync on, confirmed by the indicator): log "tick on every 2 of the display's vblanks (240 Hz)".
  Presented median 19 ms (~52 FPS), cycling ~14.5 / 27.7 / 19 ms. The user: the videos stutter badly, main menu 1% low
  1.7 FPS. Rejected.
- It also showed the T-V120 explanation was wrong: with G-Sync on there is no fixed refresh to beat against. Why the
  T-V120 presents snapped to a 4.167 ms grid stayed open; the baseline recheck could not reproduce it.

## History and pitfalls

- Only on a fixed-refresh display (G-Sync / FreeSync off) could a display-locked tick make sense, and no such run was
  made (overturned 2026-12-01: issue #5 run 5 ran it at a fixed 60 Hz, G-Sync off, VSync on, with a flip trace;
  not taken, see Evidence). To retry it, the run needs VRR off, confirmed, plus a flip trace and a measured
  display-side time (PresentMon), because the present calls do not show the display.
