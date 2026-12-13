Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 14

## 12. Run T10: b1 judders on stairs; b1 redesigned as a retry (fix built)

Fix built `a5025ac`; not run.

**T10** (2026-11-27 19:16-19:27, 237 FPS, dev build, `GOW3_DAN_TRACE=1`, `GOW3_DAN_MIN_STEP=1`, fix D off; dumps
`user/logs/dan-trace/20261127-191647-1.csv` .. `20261127-192704-9.csv`). The user: b3 (first move from rest) looks
normal; b1 with its debt judders badly on stairs. Dump 9 [found]: at each stair edge one tick moved 15-18 cm (+5-17 cm
up: the lengthened probe), then 2-7 ticks at 0.00 (kind 8, the debt paid back), then normal 3-5 cm ticks. The stock
step-up already works on stairs at 237 FPS. 16b1d36's b1 (section 11.2's b1 rows and the debt) is replaced.

### 12.1 b1 now (decided with the user)

- The game's StepUp runs first, unchanged. A step-up it takes is left bit for bit as it is (no lengthening, no state).
- Only when it is rejected, StepUp has put Dan back (location unchanged) and he is still walking: StepUp again with a
  forward probe of 2, 4, 8, then 15 cm in the move's direction (lengths not longer than the stock probe skipped). The
  first that is taken wins; none taken: the stock (failed) result, so MoveAlongFloor slides as stock.
- No debt, no repayment, no bJustTeleported for b1. After a taken retry PhysWalking would set Velocity = displacement /
  dt (8 cm in 4 ms: ~1,900 cm/s), so the PhysWalking wrapper puts the horizontal velocity back to the tick's own
  (CalcVelocity's, read just before the retry) when the recompute made it faster. Dan moves the extra few cm once and
  keeps his normal speed.
- The 30 FPS gate stays (no retry at 30 FPS and below); b2 and b3 unchanged; switch values unchanged.
- Cost: a rejected step-up is tried up to 4 more times (each up, forward, down sweep), only in ticks where the stock
  one failed (at a wall: up to 4 extra StepUps a tick while Dan pushes into it).
- Trace: kind 1 N rows = one per rejected stock step-up that was retried (stock probe, the length taken or 0, retries
  made, 1 / 0); kind 8 is gone. `dan_trace.py` still reads 16b1d36 dumps (labelled).
- Test (`dan-min-step-test`, dev and release, `--images`): a stair the stock step-up takes: one call, untouched; a
  3.5 cm lip: retried at 4 cm, taken, velocity 812 kept, next tick the stock 3.43 cm; a 6 cm lip: 8 cm; a 20 cm one:
  4 / 8 / 15 rejected, the stock result; 60 FPS 13.5 -> 15; 30 FPS no retry; from rest 0.09 -> 8 (2, 4 rejected),
  velocity 21.6 kept.

### 12.2 Dumps 6-8: Dan on the drain pipe 1.5 m up [found, from the trace]

- **Dump 7** (F7, moved 0.0 cm in its last 2 s): Dan at (68300.1, -8451.3, 988.2), ~150 cm above the sidewalk
  (~837), against SV_RainDrain_12 (n (0.45, 0.89, 0.08)). He got there by jumping next to the pipe / farmhouse corner
  (three jumps, vz ~1,120 cm/s, ticks 95312, 95527, 95696); the third ended at tick 95721 with PhysFalling's "Hit.Time
  == 0 -> landed" (a W row): walking with no walkable floor (floor 102.4 cm below = the pipe, flags 0xc1). Then
  stage 2: one walk and one fall iteration a tick, every move blocked by the pipe (2,208 stuck moves in the last
  600 ticks, 96 % pointing out of the pipe: sliding along it), no penetration, no step-up (MoveAlongFloor returns at
  once without a walkable floor). b1 cannot help here (no MoveAlongFloor, no StepUp); b2 only changed stand-offs.
  **Fix D (off in this run) would have fired** after 0.5 s: stage 2 with evidence (96 % > 5 %, and with the stick
  released no evidence is needed): falling if 2 / 6 / 12 cm below are free, else the new search straight down toward
  the floor.
- **Dump 8** (event-land-nofloor): the same spot, stick released, 550 W rows (the landing rule every other tick) for
  ~5 s, then a jump of 60 m to (65564.4, -3072.7, 97.3) with Dan's component replaced (dan_changes 3): a respawn or
  checkpoint reload, not an escape. Fix D's stage 2 would have fired there too (stick released).
- **Dump 6** (event-land-nofloor): the earlier jumps at the same corner, landing with no floor at (68312, -8450, 908)
  (24 W rows); Dan came back down to the sidewalk (837.5) by himself; one earlier respawn to the same (65564, -3072,
  97). Evidence there was low (14 of 328 stuck moves out of a surface, 12 start-penetrating) with the stick held: the
  "pushing into it" state the stick guard leaves alone, and he did get out.

### 12.3 T10 retest

| Test | extra-env.txt | Where / what |
|---|---|---|
| T10b (237, dev build) | `GOW3_DAN_TRACE=1`, `GOW3_DAN_MIN_STEP=1` (fix D off) | stairs (the ones that juddered in dump 9: no judder expected, step-ups as stock); the raised slabs by the SV quay from a stop and at full speed; the drain pipe corner. Start-up line names "b1 a step-up the game rejects retried with a 2 / 4 / 8 / 15 cm probe"; F7 dumps; `dan_trace.py --compare` shows "b1 retries: n, taken" |
| T10c (237) | `GOW3_DAN_MIN_STEP=b1` alone | slabs and stairs: b1's own effect |
| T10d (60 lock) | `GOW3_DAN_MIN_STEP=1` | slabs from a stop |
| T10e (237) | `GOW3_DAN_MIN_STEP=1`, `GOW3_DAN_UNSTICK=1` | the pipe jumps of dumps 6-8: fix D's stage 2 (falling / down toward the floor) |
