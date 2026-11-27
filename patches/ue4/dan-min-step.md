---
id: dan-min-step
title: Dan's 30 FPS minimum steps (GOW3_DAN_MIN_STEP, fix (b), P19): above ~31 FPS the step-up probe (b1), the stand-off after a blocked sweep (b2) and the first move from rest (b3) are at least their 30 FPS sizes, Dan only
area: ue4
status: active
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits: 16b1d36
files: src/dan_min_step_hook.h, src/runtime_dan_min_step.c, src/runtime_dan_min_step.h, src/probe.c, src/runtime_dan_trace.c, gpu/CMakeLists.txt, tests/test_dan_min_step.c, research/tools/dan_trace.py
symbols: medievil_dms_builds, medievil_dms_check, medievil_dms_find, medievil_dms_build_stub, medievil_dms_block_bytes, install_dan_min_step, save_dan_min_step_vtable, dan_min_step_mask, runtime_dan_min_step_start, runtime_dan_min_step_wrap, runtime_dan_min_step_pullback, runtime_dan_min_step_game_pullback, runtime_dan_min_step_pullback_rule, runtime_dan_min_step_probe, runtime_dan_min_step_rest_move, runtime_dan_trace_min_step, w_stepup, w_along
switches: GOW3_DAN_MIN_STEP
tests: dan-min-step-test
docs: study-dan-stuck-p19.md#11-fix-b-dans-30-fps-minimum-steps-gow3_dan_min_step-fix-built, study-dan-stuck-p19.md#10-runs-t7--t8-2026-11-27
depends_on:
related: dan-unstick, dan-trace, depen-min-move, game-update-0102
checked:
---
## What it does

The user (2026-11-27): at 30 FPS Dan steps over raised slabs and bumps with the stick held; at 60 he hangs on them
from a stop, at 240 even at full speed. The three per-tick sizes that shrink with dt (study 3, 10, 11) get a minimum,
for Dan's UOBCharacterMovementComponent only (owner class `BP_df_character_C`), on ticks shorter than 1/30 s - 1 ms;
at 30 FPS and below nothing changes. Lengths are capped at 15 cm.
- **b1** (StepUp, vtable +0x6c8, inside Dan's MoveAlongFloor): forward probe = probe + (m30 - this tick's move),
  m30 = |MoveVelocity.xy| / 30, from rest a / 30^2. 237 FPS full speed 3.43 -> 15 cm; 60 FPS 13.5 -> 15; from rest
  0.09 (237) / 1.42 (60) -> 5.69. A lengthened step-up that succeeds sets bJustTeleported (CalcVelocity's velocity
  kept) and its extra length is a **debt**: the next MoveAlongFloor moves are shortened (velocity kept) until it is
  paid, so stairs and bumps are not crossed faster than at 30 FPS (test: 7 ticks at a slab = 7 stock moves).
- **b2** (the sweep copy's PullBackHit block, a code patch): a blocked sweep of Dan's that is mostly sideways, not in
  ResolvePenetration and not one of b1 / b3's lengthened moves, keeps the stand-off the same move gets at 30 FPS:
  DesiredTimeBack = clamp(0.1 Dist k, 0.1, 1) / Dist + 0.001, k = (1/30) / dt; never less than the game's; Time clamped
  at 0 as before. 237 FPS walking 3.43 cm: 0.35 -> 1.0 cm; 60 FPS from rest 1.42 cm: 0.14 -> 0.28.
- **b3** (MoveAlongFloor, vtable +0x830): a walking tick that starts from rest (|Velocity.xy| < 1 cm/s, no slide, the
  stick held, the move one tick of acceleration) moves at least a / 30^2 (5120: 5.69 cm) along the velocity;
  bJustTeleported when it went further than the stock move, so the velocity integration is unchanged.

## Invariants

- Unset / 0: nothing installed (`Dan minimum steps (fix (b)): off (GOW3_DAN_MIN_STEP unset; nothing patched)`). `1`:
  all three; `b1`, `b2`, `b3` alone or joined by `+` / `,` (A/B one at a time); anything else: off with the reason.
  The block patch only with b2.
- Hooked only if, for one build, the six UOB vtable slots (+0x320 tick, +0x470 move, +0x480 character
  ResolvePenetrationImpl, +0x6c8 StepUp, +0x7f8 PhysWalking, +0x830 MoveAlongFloor) of the vtable **as shipped**
  (copied before fix B's check, the trace and fix D, `save_dan_min_step_vtable`) hold base + the functions, the seven
  heads match, PhysWalking calls MoveAlongFloor through +0x830 and tests bJustTeleported (+0x3b3 bit 5) before
  "Velocity = displacement / dt", MoveAlongFloor calls StepUp through +0x6c8 and ORs !bMaintainHorizontalGroundVelocity
  after it, and the pull-back block (sweep + 0x59b, 0x7c bytes, its five constants by value), the bytes before it, the
  two loops' heads and `test al, al` after them match. Layout identical in both builds.
- The block is replaced by: DistSq into xmm0, call a 15-byte stub (`push rax; movabs rax; call rax; pop rax; ret`: al
  = the sweep's bHadBlockingHit is live), reload the hits pointer, `cmp ebx, 8`, jump into the block's own vector /
  scalar loops; the rest int3. Nothing jumps into the block but at its end (capstone scan of both builds, study 11).
  The helper returns the game's -DesiredTimeBack bit for bit (same instructions, test: 1,077 lengths, and the game's
  own block + loops run unpatched vs patched from a copy of each image: 104 of 104 cases identical, al kept) unless
  Dan's move wrapper set the scale for this sweep (thread-local).
- Installed last (after fix D): it wraps whatever the slots hold (game -> fix (b) -> fix D -> trace -> function).
- Game thread only; other components: one compare and the call. No lock, no allocation, no log line.

## Interactions

- dan-unstick (fix D): independent; judge (b) with fix D off (`GOW3_DAN_UNSTICK` unset). With both, fix D still acts
  after 0.5 s without progress.
- dan-trace: with the dev trace on, every change is an N row (kind 1 probe, 2 stand-off, 4 from rest, 8 debt);
  `dan_trace.py --compare` prints counts and before -> after medians. Lengthened step-ups and from-rest moves set
  bJustTeleported, which the trace's `F_TELEPORTED` flag shows too.
- depen-min-move (fix B): independent (its (iv) MTD sweeps run inside ResolvePenetration: b2 leaves them alone).

## Evidence

- `dan-min-step-test` (2026-11-27, dev and release trees, `--images`): both images match their own row only; every
  check fails on a one-byte change (21 sites); the game's pull-back reproduced bit for bit; the real block and loops
  unpatched vs patched identical with no Dan context, Dan's 237 FPS sweeps get the rule's Time on 299 of 299 hits, a
  hit 0.5 cm ahead of a 3.43 cm move: Time 0.045 -> 0 (the move shorter than the stand-off stays at its start); the
  wrappers: b3 5.69 cm from rest at 237 / 60, 30 FPS stock (the game's MoveVelocity pointer handed through); b1 3.43
  -> 15 at a slab, velocity 812 kept, debt 11.57 paid, 7 ticks = 7 stock moves; 60 FPS 13.5 -> 15; 30 FPS 27.07
  unchanged; from rest 5.69; b2 only sideways, not in a resolve, not at 30 FPS, not for an NPC. Fix built `16b1d36`; not run.

## History and pitfalls

- The user asked for minimums, not interpolated fixed-step movement (study 10). The debt is part of b1: without it a
  lengthened step-up adds up to 12 cm per stair or bump at 237 FPS (stairs ~1.8x faster).
- "At least |Velocity| / 30" literally would also lengthen 30 FPS probes whose hit came part way through the move; the
  rule adds the time the 30 FPS frame would still have had, which is 0 at 30 FPS.
