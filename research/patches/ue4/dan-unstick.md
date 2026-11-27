---
id: dan-unstick
title: Dan unstick safety net (GOW3_DAN_UNSTICK, fix D, P19): after 0.5 s stuck (every move blocked at t = 0, or walking with no floor) Dan is moved to a free spot found with the game's OverlapTest
area: ue4
status: active
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits: 5bafe27
files: src/dan_unstick_hook.h, src/dan_unstick_logic.h, src/runtime_dan_unstick.c, src/runtime_dan_unstick.h, src/probe.c, gpu/shim/gow3_levels.cpp, gpu/CMakeLists.txt, tests/test_dan_unstick.c
symbols: medievil_dus_builds, medievil_dus_check, medievil_dus_find, dus_note_move, dus_tick, dus_fired, dus_find_spot, dus_path_down, install_dan_unstick, runtime_dan_unstick_start, runtime_dan_unstick_wrap, gow3_fname_equals, last_safe, occupied, prepare, act
switches: GOW3_DAN_UNSTICK
tests: dan-unstick-test
docs: study-dan-stuck-p19.md#9-the-2026-11-26-dumps-the-in-mesh-wedge-and-fix-d-fix-built-5bafe27, study-dan-stuck-p19.md#92-what-the-games-stuck-path-does-confirmed-in-code-the-i-effect-found-in-the-dumps, study-dan-stuck-p19.md#94-fix-d-gow3_dan_unstick-fix-built-5bafe27
depends_on:
related: dan-trace, depen-min-move, game-update-0102
checked:
---
## What it does

Two stuck states the stock depenetration cannot leave (study 9.2): stage 1, every move start-penetrating or blocked at
t = 0 while (i) "teleport by MTD" reports success but never moves Dan (the game's custom-collider move drops his
non-sweep moves); stage 2, walking in mid-air after PhysFalling's "side step blocked at Hit.Time == 0 -> landed" rule.
UOB vtable slots +0x320 / +0x470 are wrapped; after 0.5 s within 1 cm (src/dan_unstick_logic.h) Dan is moved to the
first spot the game's `OverlapTest` finds free (capsule + 1 cm; along the blocking normals, up, a ring up to 60 cm,
LastSafeLocation) with his component's own `MoveComponentImpl` (no sweep, TeleportPhysics), velocity and slide
zeroed; stage 2 tries `SetMovementMode(Falling)` first when the capsule is free below. Release and dev builds.

## Invariants

- Unset / 0: nothing installed (line `off (GOW3_DAN_UNSTICK unset; nothing patched)`); other values: off with the reason.
- Hooked only if, for one build, slots +0x320 / +0x470 / +0x468 / +0x588 of 0x4ec97e0 hold base + TickComponent,
  MoveUpdatedComponentImpl, OverlapTest (01.02 0x1eda480, 01.00 0x1ed7800), SetMovementMode (0x1e9bfa0 / 0x1e99320),
  the five heads match (MoveComponentImpl 0x1ee2000 / 0x1edf380 too), branch (i)'s OverlapTest block and UOB's
  no-collider `call [r10+0x470]` match; else `unavailable` with the reason. +0x320 / +0x470 may hold the Dan trace's
  wrappers: `install_dan_unstick` runs after `install_dan_trace` and calls them.
- At run time Dan's UpdatedComponent's vtable +0x470 must be MoveComponentImpl and the shape a capsule; else no move,
  one line, idle for that component.
- Never the CMC's MoveUpdatedComponent for the move (it drops non-sweep moves for Dan). Offsets <= 60 cm (less than
  the capsule's 100 cm diameter). At most one unstick a second (game time); one log line per unstick; a spot without a
  free candidate is reported once, retried every second, after 3 failures every 10 s.
- Stage 1 needs evidence beyond "every move blocked": a start-penetrating move, or a move blocked at t = 0 with
  direction . normal >= -0.02. A push into a wall or a corner (moves into their surfaces) must not fire (test).
- Game thread only (Dan's tick); components other than Dan's: one compare and the call. Dan = owner class
  `BP_df_character_C` via `gow3_fname_equals` (gow3_levels.cpp, both builds).

## Interactions

- dan-trace: shares the decision header; with both on, every unstick is a U row and an event dump (event-unstick).
- depen-min-move: independent (fix B lengthens (iv); fix D acts after 0.5 s of no movement). One change per launch.
- game-update-0102: one row per build.

## Evidence

- `dan-unstick-test` (2026-11-26, dev and release trees, real images): each image matches its own row only; every
  check fails on a one-byte change; the decision fires after 120 ticks at 237 FPS (31 at 60) for the dump 2 / 3 / 4 / 9
  patterns, not for a wall slide, a head-on push, a corner, the stick released, a near floor, drift; 1 s cool-down;
  the wrappers: unstick 2.3 cm along the normals after 0.506 s, a repeat >= 8 cm, stage 2 falling then the move,
  "no free spot", an NPC untouched. Fix built `5bafe27`; not run.

## History and pitfalls

- Study 4 planned `AActor::TeleportTo` / `FindTeleportSpot`; replaced by the own search because the dumps showed the
  game's own teleport path ((i), non-sweep) cannot move Dan, and OverlapTest is what (i) already trusts.
- Risks to watch: a visible pop (2-60 cm), unsticks in scripted moves (it needs walking, 0.5 s without progress).
