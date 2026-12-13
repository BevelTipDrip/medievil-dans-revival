---
id: depen-min-move
title: "Depenetration minimum move (GOW3_DEPEN_MIN_MOVE, fix B, P19): ResolvePenetrationImpl's last fallback (iv) moves at least one 30 FPS frame of the velocity (Velocity / 30, at most 50 cm)"
digest: Off by default; the helper must keep rbx, rbp, r12-r15 and the stack slots the game reads, and install_depen_min_move must run before install_dan_trace.
area: ue4
status: active
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - f87f511
files:
  - src/depen_min_move_hook.h
  - src/runtime_depen_min_move.c
  - src/runtime_depen_min_move.h
  - src/probe.c
  - gpu/CMakeLists.txt
  - tests/test_depen_min_move.c
symbols:
  - medievil_dmm_builds
  - medievil_dmm_check
  - medievil_dmm_find
  - medievil_dmm_build_stub
  - medievil_dmm_site_bytes
  - install_depen_min_move
  - runtime_depen_min_move
  - runtime_depen_min_move_rule
  - runtime_depen_min_move_start
switches:
  - GOW3_DEPEN_MIN_MOVE
tests:
  - depen-min-move-test
docs:
  - study-dan-stuck-p19/study-dan-stuck-p19-03-penetration-resolution-in-this-build.md
  - study-dan-stuck-p19/study-dan-stuck-p19-05-fixes.md
  - study-dan-stuck-p19/study-dan-stuck-p19-09-fix-b-and-the-dan.md
depends_on: []
related:
  - "[[dan-trace]]"
  - "[[game-update-0102]]"
  - "[[dev-tools-build]]"
checked:
---
## What it does

`UMovementComponent::ResolvePenetrationImpl` (01.02 0x1edafc0, 01.00 0x1ed8340) tries four ways out of a
penetration; the last, (iv), sweeps by MTD + this frame's attempted move (`Hit.TraceEnd - Hit.TraceStart` through
`ConstrainDirectionToPlane`). At 237 FPS that move is 3.4 cm where the PS4 had 27, so the MTD that already failed sets
the direction and Dan stays wedged (P19). The 6-byte `call [rax+0x4d8]` (01.02 0x1edb2d1, 01.00 0x1ed8651) becomes
`call stub; nop`; the 12-byte stub jumps to `runtime_depen_min_move`, which makes the virtual call itself, then
lengthens the result to `min(|Velocity| / 30, 50)` cm in its own direction (the velocity's when the move is under
0.05 cm). Never shorter. Release and dev builds; `GOW3_DEPEN_MIN_MOVE=1`, off by default; one start-up line
`Depenetration minimum move (fix B): ...`.

## Invariants

- Unset / 0 (and no dev-build `GOW3_DAN_TRACE=1`): no stub, no byte changes; the line says `off ... nothing patched`.
  Any other value: off with the reason. With the dev build's Dan trace on, the site is hooked with adjust 0: every
  move handed back unchanged (bit for bit in the test), the line says `off, site observed for the Dan trace`.
- Hooked only if, for one build: the 0x24 set-up bytes + the call (one match in each real image) and the 0x21 bytes of
  the zero test after it, ResolvePenetrationImpl's prologue at call - 0x311, the character override (01.02 0x1ea1f80,
  01.00 0x1e9f300) calling it at +9, the UOB vtable (0x4ec97e0) slots +0x480 / +0x4d8 holding that override and
  `ConstrainDirectionToPlane` (01.02 0x1eda910, 01.00 0x1ed7c90), whose 0x51 bytes match; else `unavailable`.
- `install_depen_min_move` runs before `install_dan_trace` (the trace rewrites slot +0x480 this checks).
- The helper is entered as the replaced call's target (rsp = 8 mod 16): System V, rdi = this, xmm0 = x, y,
  xmm1 = z in and out. It keeps rbx, rbp, r12-r15 (the game's live registers: r13 this, rbx the saved move flags,
  r14 the stack guard) and the stack; the test checks them and two stack slots the game reads after the call.
- The rule: `Velocity` = UMovementComponent +0x104; no velocity, NaN or inf: unchanged; a near-zero move takes the
  velocity's direction scaled to the minimum and goes through the plane constraint again. Every movement component
  (Dan, NPCs) reaching (iv); (i)-(iii) and normal moves untouched. No lock, no allocation, no log line.

## Interactions

- dan-trace: the trace observes (iv) through this site (B rows, the F rows' `fallbacks` / `lengthened` counts, R rows'
  flag 2); with both on, a dump shows the fix acting.
- game-update-0102: one row per build; the block is identical in both builds, found by its bytes.
- dev-tools-build: a game patch outside `GOW3_DEV_TOOLS`; only the trace report is dev-only.
- Not combined with fix A (`p.MoveIgnoreFirstBlockingOverlap=1`) in one launch (study 5: one change per launch).

## Evidence

- `depen-min-move-test` (2026-11-26, dev and release trees): both real images match their own row only (block and
  ConstrainDirectionToPlane bytes one hit each); every check fails on a one-byte change; on guest-like code built
  from the game's own block and ConstrainDirectionToPlane: unpatched and observe-only results identical; 237 FPS
  3.43 cm -> 27.07 cm; 30 FPS unchanged; zero move with 600 cm/s -> 20 cm along the velocity; 3000 cm/s capped at
  50 cm; the plane constraint applied first; rbx / r13-r15, rbp, rsp and the stack slots intact. Cost (hot):
  game's call ~3.5 ns, stub + helper ~6-8 ns, only after three failed resolutions. Fix built `f87f511`; not run in the game.

## History and pitfalls

- Design: study-dan-stuck-p19.md 4 (fix B) and 2 (the branches). Not possible as an XML byte patch (no room for the
  length test). The study's pseudo-code kept a zero move unchanged; the built rule (the user's) uses the velocity's
  direction below 0.05 cm, because world coordinates of 30-100 m resolve only ~0.004-0.008 cm and a scaled-up
  tiny move would keep that rounding as its direction.
- Risk to watch in T3 / T6: a visible pop (a swept step of up to 27 cm, as on the PS4; capped at 50 for a stale high
  velocity after a knock-back), NPCs and projectiles that also reach (iv).
