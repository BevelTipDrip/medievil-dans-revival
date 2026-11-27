---
id: dan-trace
title: GOW3_DAN_TRACE: Dan's movement state per tick and every penetration / step-up / push event, dumped on F7 or when he is stuck (dev build, P19 S1)
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits: f87f511
files: src/dan_trace_hook.h, src/runtime_dan_trace.c, src/runtime_dan_trace.h, src/probe.c, src/runtime_depen_min_move.c, gpu/shim/gow3_overlay.cpp, gpu/CMakeLists.txt, tests/test_dan_trace.c, research/tools/dan_trace.py
symbols: medievil_dan_trace_builds, medievil_dan_trace_check, medievil_dan_trace_find, medievil_dan_slot_offsets, install_dan_trace, runtime_dan_trace_start, runtime_dan_trace_wrap, runtime_dan_trace_wrap_native, runtime_dan_trace_hotkey, runtime_dan_trace_fallback, is_dan, tick_end, trigger, write_ring
switches: GOW3_DAN_TRACE
tests: dan-trace-test
docs: study-dan-stuck-p19.md#6-dan-state-trace-s1-design, study-dan-stuck-p19.md#7-repro-and-test-plan, study-dan-stuck-p19.md#8-fix-b-and-the-dan-trace-s1-fix-built-2026-11-26
depends_on: dev-tools-build, depen-min-move
related: physx-queries, game-update-0102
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
- Dumps: **F7** (taken at Dan's next tick) and automatic: stick held 0.5 s of game time within 2 cm, with a
  start-penetrating move, a stuck call, a failed resolve or a flat fall in that time (one per 15 s, 10 a run, 20
  dumps a run in all). `research/tools/dan_trace.py <csv>`: the last 2 s and a tick timeline (`--events`).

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

- `dan-trace-test` (2026-11-26, dev tree): both real images match their own row (and fix B's site); every check
  fails on a one-byte change; simulated wedge at 237 FPS: automatic dump after 120 ticks (0.506 s), rows exact
  (4 M, 2 P, 1 R ending in iv with fix B's 3.43 -> 27.07 cm, 1 B, 1 L, 1 K per tick; the push named
  `SetInvoluntaryMotion <- Update <- BP_GrainGrinder_C`), no second automatic dump within 15 s, F7 dump at the next
  tick, no dump while walking free or with the stick released, an NPC's calls forwarded untouched. Cost (hot): an
  NPC's move through the wrapper +0.8 ns, Dan's recorded tick ~0.1 us. Fix built `f87f511`; not run in the game.

## History and pitfalls

- Design: study-dan-stuck-p19.md 6 (S1). Built with a tick index as the join key (no flip hook). The study's
  optional per-collider rows (the sweep copy's call in MoveUpdatedComponentImpl) are not built.
