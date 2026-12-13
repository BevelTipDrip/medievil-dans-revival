---
id: dan-trace
title: "GOW3_DAN_TRACE: Dan's movement state per tick and every penetration / step-up / push event, dumped on F7 or when he is stuck (dev build, P19 S1)"
digest: "Dev build, GOW3_DAN_TRACE=1 (off: nothing installed); hooks only if every slot and byte check passes; wrappers stay passive; no lock or log on the hot path."
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - f87f511
  - 5bafe27
  - 16b1d36
files:
  - src/dan_trace_hook.h
  - src/runtime_dan_trace.c
  - src/runtime_dan_trace.h
  - src/dan_unstick_logic.h
  - src/probe.c
  - src/runtime_depen_min_move.c
  - gpu/shim/gow3_overlay.cpp
  - gpu/CMakeLists.txt
  - tests/test_dan_trace.c
  - research/tools/dan_trace.py
symbols:
  - medievil_dan_trace_builds
  - medievil_dan_trace_check
  - medievil_dan_trace_find
  - medievil_dan_slot_offsets
  - install_dan_trace
  - runtime_dan_trace_start
  - runtime_dan_trace_wrap
  - runtime_dan_trace_wrap_native
  - runtime_dan_trace_hotkey
  - runtime_dan_trace_fallback
  - runtime_dan_trace_unstick
  - runtime_dan_trace_min_step
  - runtime_dan_trace_wrapper
  - runtime_dan_trace_test_events
  - is_dan
  - tick_end
  - trigger
  - event
  - write_ring
switches:
  - GOW3_DAN_TRACE
tests:
  - dan-trace-test
docs:
  - study-dan-stuck-p19.md#6-dan-state-trace-s1-design
  - study-dan-stuck-p19.md#7-repro-and-test-plan
  - study-dan-stuck-p19.md#8-fix-b-and-the-dan-trace-s1-fix-built-2026-11-26
  - study-dan-stuck-p19.md#9-the-2026-11-26-dumps-the-in-mesh-wedge-and-fix-d-fix-built-5bafe27
depends_on:
  - "[[dev-tools-build]]"
  - "[[depen-min-move]]"
related:
  - "[[physx-queries]]"
  - "[[game-update-0102]]"
  - "[[dan-unstick]]"
  - "[[dan-min-step]]"
checked:
---
## What it does

Dev build only, `GOW3_DAN_TRACE=1`. Ten slots of UOBCharacterMovementComponent's vtable (0x4ec97e0, both builds:
TickComponent, MoveUpdatedComponentImpl, GetPenetrationAdjustment, ResolvePenetrationImpl, SlideAlongSurface, StepUp,
OnCharacterStuckInGeometry, PhysWalking / Falling / Flying) and the SetInvoluntaryMove native's exec pointer
(0x4ece9d8) point at host wrappers; fallback (iv) is seen through fix B's site (depen-min-move, observe-only unless
`GOW3_DEPEN_MIN_MOVE=1`). Dan's component = the one whose owner's class is `BP_df_character_C`.
- F row per tick: location before / after, yaw, velocity, stick acceleration, slide, pending impulse, floor, mode,
  flags, and counts: moves, start-penetrating, blocked, resolves by the branch they ended in (none, i, ii, iii, iv,
  iv-zero) and resolved, step-ups, stuck calls, slides, impulses, (iv) fallbacks and how many fix B lengthened.
- Event rows M (move), R (resolve, with the branch), P (MTD), S (step-up), K (stuck), L (slide), I (push, with the
  Blueprint caller and its class), B ((iv) attempted move before / after fix B); hit actors by name.
- Two pairs of rings (8,192 ticks + 131,072 events, 27 MB in all), game thread only; a dump swaps rings and a writer
  thread writes `user/logs/dan-trace/<date-time>-<n>.csv` and one `Dan trace: dump ...` line in the run log.
- Dumps: **F7** (taken at Dan's next tick) and automatic: `auto-stuck` (stick held 0.5 s of game time within 2 cm,
  with a start-penetrating move, a stuck call, a failed resolve or a flat fall), `auto-blocked` (the same with every
  swept move blocked at t = 0, no penetration needed), `auto-nofloor` (walking with no walkable floor in reach for
  0.5 s), and 1 s of game time after an event: `event-stuck-call`, `event-resolve-moved` / `event-teleport` (1 cm or
  more), `event-land-nofloor`, `event-unstick` (fix D). One automatic dump per 15 s, 10 a run, 20 dumps in all.
- Rows W (a fall ended walking with no walkable floor), J (Dan moved outside his movement component between ticks),
  U (fix D), N (fix (b) changed a move: kind 1 step-up probe, 2 stand-off, 4 move from rest, 8 move shortened by the
  debt; before / after; written inside Dan's tick only); F rows end with this tick's free / stuck moves and the shared decision's window (src/dan_unstick_logic.h).
  A dump's events are those of its F rows' ticks (header `events_older_dropped=`). `research/tools/dan_trace.py
  <csv>`: the last 2 s, the game's stuck path per resolve branch, per-dump metrics, a tick timeline (`--events`);
  `--compare a.csv b.csv ...` one column per dump (237 vs 60 FPS).

## Invariants

- Release build: compiled out (`#if GOW3_DEV_TOOLS`: the install, the F7 key, the helper's report, the whole .c).
- Off: nothing installed; the F7 test in the overlay calls one function that loads one int (then the key goes on).
- Hooked only if, for one build, every slot holds base + its function, each function's first bytes match (identical
  in both builds), the character ResolvePenetrationImpl calls its super at +9, the pair's name is
  `SetInvoluntaryMove` with the exec's prologue, and GetPenetrationAdjustment + 0x5f calls FWeakObjectPtr::Get
  (01.02 0xb28260, 01.00 0xb255e0); else `unavailable` with the build, reason and slot.
- Passive: every wrapper calls the original with the same arguments and returns its result unchanged (bools and enums
  passed as full 32-bit registers, FVector returns in xmm0 / xmm1); OutHit is never substituted.
- Components other than Dan's: one pointer compare per call (the tick: 3 loads and a compare); a class text is looked
  up once per new class (256 rejected classes kept). A second component of Dan's class while his still ticks (< 0.5 s)
  is not traced.
- The rings are written by the thread that ticks Dan only; the hand-over is one store + a condition-variable signal;
  no allocation, lock or log line on the hot path. The I row reads Stack.PreviousFrame (+0x70) only when it lies
  above Stack within 1 MiB.

## Interactions

- depen-min-move: shares its site; `install_depen_min_move` runs first (it checks slot +0x480). With both on the F
  rows' `lengthened` and R rows' flag 2 show fix B acting.
- physx-queries: independent hooks; both can run in one launch (both cost a little game-thread time).
- F7: not used by the port (F8 WPR, F9 upscaler / pad recording, F10 motion view, F11 capture, F12 screenshots, Insert
  menu); the launcher lets F1-F11 be bound to pad buttons: a binding on F7 still reaches the game.

## Evidence

- 2026-11-26, run (ten dumps at 237 FPS, study 9.1): stage 1 at SV_RainDrain_12 / the farmhouse, stage 2 after a jump
  (walking 1 m up, floor 102.4 cm below); dump 2 showed the stale-event problem (84,187 events of ticks before its
  first F row), fixed in `5bafe27`. `dan-trace-test` (dev tree): the old checks plus auto-blocked / auto-nofloor at
  0.5 s, the four event dumps 1 s later, W / J / U rows, older events dropped. Fix built `5bafe27`; not run.

- `dan-trace-test` (2026-11-26, dev tree): both real images match their own row (and fix B's site); every check
  fails on a one-byte change; simulated wedge at 237 FPS: automatic dump after 120 ticks (0.506 s), rows exact
  (4 M, 2 P, 1 R ending in iv with fix B's 3.43 -> 27.07 cm, 1 B, 1 L, 1 K per tick; the push named
  `SetInvoluntaryMotion <- Update <- BP_GrainGrinder_C`), no second automatic dump within 15 s, F7 dump at the next
  tick, no dump while walking free or with the stick released, an NPC's calls forwarded untouched. Cost (hot): an
  NPC's move through the wrapper +0.8 ns, Dan's recorded tick ~0.1 us. Fix built `f87f511`; not run in the game.

- `dan-trace-test` (2026-11-27, dev tree): the old checks plus N rows (6 written inside two ticks, one between ticks
  dropped); auto-nofloor now on the decision's literal bit (`DUS_NOFLOOR_ALL`), unchanged by fix D's stick guard.
  `dan_trace.py --compare`: fix (b) rows per kind with before -> after medians. Fix built `16b1d36`; not run.

## History and pitfalls

- Design: study-dan-stuck-p19.md 6 (S1). Built with a tick index as the join key (no flip hook).
- The old "just-teleported (stuck path)" label counted bJustTeleported, which every resolve that reports success sets
  (the (i) no-ops of stage 1 too); dan_trace.py now says so and shows whether each branch moved Dan. The study's
  optional per-collider rows (the sweep copy's call in MoveUpdatedComponentImpl) are not built.
