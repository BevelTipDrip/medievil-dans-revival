Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 09

## 8. Fix B and the Dan trace S1: fix built (2026-11-26)

Cards [ue4/depen-min-move](../../patches/ue4/depen-min-move.md) and [tooling/dan-trace](../../patches/tooling/dan-trace.md).
**Fix built `f87f511`; not run.** Tests `depen-min-move-test` (dev and release trees) and `dan-trace-test` (dev tree) pass,
both with `--images research-data/fname-research-20261122` (the real 01.00 / 01.02 images).

**Fix B** (`src/depen_min_move_hook.h`, `src/runtime_depen_min_move.c`, `install_depen_min_move` in `src/probe.c`;
release and dev builds). `GOW3_DEPEN_MIN_MOVE=1`, off by default (unset / 0: nothing patched).
- Site per build (byte-checked): the (iv) block of section 2 (0x24 bytes + `ff 90 d8 04 00 00`, one match in each
  image) and the zero test after it; ResolvePenetrationImpl's prologue at call - 0x311 (01.02 0x1edafc0, 01.00
  0x1ed8340); the character override (0x1ea1f80 / 0x1e9f300) calling it at +9; UOB vtable 0x4ec97e0 slots +0x480 /
  +0x4d8; ConstrainDirectionToPlane's 0x51 bytes (0x1eda910 / 0x1ed7c90, no rip-relative operand).
- The call becomes `e8 <rel32> 90` to a 12-byte stub (`movabs rax, helper; jmp rax`): the helper is entered exactly
  as the replaced call's target. ABI: System V, rdi = this, xmm0 = x, y, xmm1 = z in and out; callee-saved rbx, rbp,
  r12-r15 kept (the game uses r13 = this, rbx = the saved MoveComponentFlags, r14 = the stack guard and two stack
  slots after the call; the test checks all of them); every other register is clobbered by the call it replaces.
- The helper makes the virtual call itself (`ConstrainDirectionToPlane`, vtable +0x4d8), then
  `m = min(|Velocity (+0x104)| / 30, 50)`; if `m > |d|`: `d *= m / |d|`, or, for `|d| < 0.05 cm`, the velocity's
  direction scaled to m and constrained again. Never shorter; no velocity / NaN: unchanged.
- Start-up line: `Depenetration minimum move (fix B): on, fallback (iv) moves at least one 30 FPS frame of the
  velocity (Velocity / 30, at most 50 cm) in the move's own direction (the velocity's below 0.05 cm)
  (GOW3_DEPEN_MIN_MOVE=1; game build 01.02; 1 of 1 sites matched: UMovementComponent::ResolvePenetrationImpl
  0x1edafc0, fallback (iv)'s ConstrainDirectionToPlane call at 0x1edb2d1, through a 12-byte stub to the host
  helper)`; `off (GOW3_DEPEN_MIN_MOVE unset; nothing patched)`; `off, site observed for the Dan trace` (dev build,
  trace on, fix off: every move handed back unchanged); `unavailable, nothing patched (01.00: <reason>; 01.02: ...)`.
- Test numbers: 237 FPS 3.43 cm -> 27.07 cm; 30 FPS unchanged; zero move at 600 cm/s -> 20 cm along the velocity;
  3000 cm/s -> 50 cm; plane constraint first. Cost ~6-8 ns a call vs ~3.5 ns for the game's call.

**Trace S1** (`src/dan_trace_hook.h`, `src/runtime_dan_trace.c`, `install_dan_trace`; dev build only,
`GOW3_DAN_TRACE=1`): as designed in section 6, with these choices: the tick index is the join key (no flip hook);
fallback (iv) is observed through fix B's site (B rows; R rows know the branch from it: (i) the non-sweep move,
(ii) the first sweep, (iii) the next, (iv) the sweep after the B row, iv-zero when the move was zero); the I row names
`Stack.Node <- Stack.PreviousFrame.Node <- its class` (FFrame +0x10 / +0x70; +0x80 PropertyChainForCompiledIn
matches the exec's code); OutHit is never substituted (passive). F7 asks for a dump (taken at Dan's next tick);
automatic: stick held 0.5 s within 2 cm with evidence; one per 15 s, 10 a run, 20 dumps in all. Dumps land in
`user/logs/dan-trace/<date-time>-<n>.csv` (a junction to `D:\MediEvil-archive\dan-trace` since 2026-11-26), one run-log
line each: `Dan trace: dump <n> (<reason>) <file> (<MB>): ... last 2 s: <ticks>, moved <cm>, <n> start-penetrating
moves, <n> resolves (<n> failed, last ended in <branch>), <n> (iv) fallbacks (<n> lengthened by fix B), ...`.
`research/tools/dan_trace.py <csv> [--seconds S] [--ticks N] [--events] [--around TICK]` prints the summary and a
tick timeline. Start-up line: `Dan trace: on (GOW3_DAN_TRACE=1; game build 01.02; 10 of 10
UOBCharacterMovementComponent vtable slots at 0x4ec97e0 and the SetInvoluntaryMove native wrapped; fallback (iv)
through the fix B site; rings 2 x (8192 ticks + 131072 events), 27 MB; dumps on F7 and when Dan is stuck, to ...)`.

**Running T1-T6** (each one launch with the user's go; Advanced > Diagnostics > Development build for the trace;
switches in `extra-env.txt`; medievil.ini re-read before each launch):

| Test | extra-env.txt | Start-up lines to check |
|---|---|---|
| T1 (237 cap) | `GOW3_DAN_TRACE=1` (dev build) | `Dan trace: on (...)`; `Depenetration minimum move (fix B): off, site observed for the Dan trace` |
| T2 (cap 60, then 30) | same | same |
| T3 (237) | `GOW3_DAN_TRACE=1`, `GOW3_DEPEN_MIN_MOVE=1` (dev build: the dumps show fix B acting) | `... (fix B): on, fallback (iv) moves at least ...` |
| T4 (237) | `GOW3_DAN_TRACE=1`, `GOW3_UE4_CVARS=p.MoveIgnoreFirstBlockingOverlap=1` (fix B line `off, site observed`) | both lines as T1 |
| T5 | `GOW3_DAN_TRACE=1`, `GOW3_UE4_CVARS=p.PenetrationPullbackDistance=0.5` | as T1 |
| T6 | the chosen fix alone, release build (e.g. `GOW3_DEPEN_MIN_MOVE=1`, no trace) | the fix's line; no `Dan trace` line (release) |

Read each dump with `dan_trace.py`: the branch the stuck ticks end in (iv / iv-zero expected), the (iv) attempted
move before / after fix B, MTD lengths, step-ups onto the spout or kerb, pushes and their Blueprint callers.
