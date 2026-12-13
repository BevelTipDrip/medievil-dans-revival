Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 13

## 11. Fix (b): Dan's 30 FPS minimum steps (GOW3_DAN_MIN_STEP), fix built

Card [ue4/dan-min-step](../../patches/ue4/dan-min-step.md). **Fix built `16b1d36` (2026-11-27); not run.** The user's request
(section 10): no interpolated fixed-step movement; clamp the step-up probe, the pull-back and the first move from rest
to minimums of their 30 FPS sizes. Release and dev builds, `GOW3_DAN_MIN_STEP=1` (all) or `b1` / `b2` / `b3` joined by
`+`, off by default (unset: nothing patched). Dan's movement component only. A tick takes part only when dt < 1/30 s -
1 ms (above ~31 FPS), so at 30 FPS and below nothing changes (test: the game's own MoveVelocity pointer is handed
through at 30 FPS). Lengths at most 15 cm.

### 11.1 Sites [confirmed in both builds, identical layout]

| What | 01.00 | 01.02 | Use |
|---|---|---|---|
| UOB vtable | 0x4ec97e0 | 0x4ec97e0 | slots +0x320 / +0x470 / +0x480 / +0x6c8 / +0x7f8 / +0x830 wrapped (data writes) |
| UOB TickComponent (+0x320) | 0x651830 | 0x653b10 | Dan found (owner class), the tick's dt |
| UOB MoveUpdatedComponentImpl (+0x470) | 0x6519d0 | 0x653cb0 | b2: the stand-off scale for each of Dan's sweeps (thread-local) |
| UCMC ResolvePenetrationImpl (+0x480) | 0x1e9f300 | 0x1ea1f80 | b2 off inside (its MTD sweeps keep the stock stand-off) |
| UCMC StepUp (+0x6c8) | 0x1eac2a0 | 0x1eaef20 | b1: the forward probe = its Delta argument (MoveAlongFloor's `Delta * (1 - PercentTimeApplied)`, `mov rax, [rax+0x6c8]` at MoveAlongFloor + 0x29f, `call rax` + 0x2c8) |
| UOB PhysWalking (+0x7f8) | 0x64f1f0 | 0x6514d0 | the velocity a walking tick starts with; calls MoveAlongFloor through +0x830 (+0x571), keeps CalcVelocity's velocity when bJustTeleported is set (`test byte [rbx+0x3b3], 0x20` at +0xb8a) |
| UCMC MoveAlongFloor (+0x830) | 0x1ea5540 | 0x1ea81c0 | b3 (InVelocity), b1's context and debt; after StepUp's success it ORs !bMaintainHorizontalGroundVelocity into bJustTeleported (+0x2d2) |
| sweep copy (custom-collider MoveComponentImpl) | 0x64b190 | 0x64d470 | b2: PullBackHit inlined at + 0x59b (0x7c bytes, 01.00 0x64b72b, 01.02 0x64da0b): DistSq [rsp+0xa0], 1 / Dist by vrsqrtss + Newton, the three cases (constants 0.1, -3, -0.5, -0.001, -0.101), then `Time = clamp(Time - DesiredTimeBack, 0, 1)` for every hit (vector loop + 0x96c for 8 hits or more, scalar + 0xa62); al (ComponentSweepMulti's bHadBlockingHit) is live to + 0xd04 (`test al, al`) |

The block becomes `vmovss xmm0, [rsp+0xa0]; call stub; mov rdx, [rsp+0x100]; cmp ebx, 8; jae vector; xor ecx, ecx;
jmp scalar` (+ int3): one loop pair for every length (the 10 cm-or-longer path had its own copies doing the same add
and clamp). The stub keeps rax. A capstone scan of the whole sweep copy in both builds found no branch into the block
except the non-sweep path's jump to its end (+ 0x617). The helper computes the game's value with the same instruction
sequence (bit for bit over 1,077 lengths; the real block and loops run unpatched vs patched from a copy of each image:
104 of 104 cases identical, al kept).

### 11.2 Rules and what they change (Dan's acceleration 5120 cm/s^2, walk 812 cm/s)

| | 237 FPS | 60 FPS | 30 FPS |
|---|---|---|---|
| b1 probe, full speed, blocked at t = 0 (16b1d36 only; replaced by the retry, section 12) | 3.43 -> 15 cm | 13.5 -> 15 | 27.07 unchanged |
| b1 probe, from rest (16b1d36 only, section 12) | 0.09 -> 5.69 | 1.42 -> 5.69 | 5.69 unchanged |
| b2 stand-off, blocked walking sweep (clamp(0.1 Dist k, 0.1, 1), k = (1/30) / dt) | 0.35 -> 1.0 cm | 1.0 (13.5 cm move: unchanged) | unchanged |
| b2 stand-off, from-rest sweep (b3 off) | 0.1 (0.09 x 7.9 = 0.7: unchanged) | 0.14 -> 0.28 | unchanged |
| b2, a 3.43 cm move hitting 0.5 cm ahead | Time 0.045 (0.15 cm moved) -> 0 (stays at the start: never behind it) | | |
| b3 first move from rest | 0.09 -> 5.69 cm | 1.42 -> 5.69 | 5.69 unchanged |

- (16b1d36 only, replaced in section 12: it juddered on stairs in T10) b1's debt: a lengthened step-up that succeeds keeps CalcVelocity's velocity (bJustTeleported, the flag StepUp
  itself sets without bMaintainHorizontalGroundVelocity) and the extra length (up to 11.6 cm at 237) is taken off the
  next MoveAlongFloor moves (shortened, velocity kept). Without it every stair or bump crossed at 237 would add ~12 cm
  (stairs ~1.8x faster than on the PS4); with it 7 ticks at a slab travel exactly 7 stock moves (test). The debt is
  dropped when the stick is released, from rest, after 0.1 s, or in a tick without MoveAlongFloor.
- b1's rule adds the time a 30 FPS frame would still have had (|v| (1/30 - dt)); "at least |v| / 30" literally would
  also lengthen 30 FPS probes whose hit came part way through the move.
- b3 also applies to every start from standing (a 5.69 cm first move in one tick, as the PS4's first frame); the
  velocity stays CalcVelocity's, so afterwards Dan accelerates as before: after 2/30 s he is 17.1 cm along, the PS4
  17.07 (its semi-implicit steps lead continuous integration by half a frame).
- b2 needs Dan's sweep to be mostly sideways (|xy| >= |z|: not StepUp's up / down sweeps, not AdjustFloorHeight),
  outside ResolvePenetration and outside b1 / b3's lengthened moves (already 30 FPS sized).

What the recorded dumps would have seen (stock -> fix (b), medians over the trace's S / M / F rows; the rules applied
offline):

| Dump | FPS | step-up probe | first move from rest | blocked sideways stand-off |
|---|---|---|---|---|
| 20261126-222642-4 (farmhouse) | 222 | 0.13 -> 4.8 cm (2,872) | 0.089 -> 5.07 (1,242) | 0.100 -> 0.142 (6,488; from-rest sweeps dominate; with b3 they are 5 cm moves: 0.5) |
| 20261126-223046-9 / -10 (street) | 222-227 | 0.10 -> 5.3 | 0.094 -> 5.2 | 0.100 -> 0.100 |
| 20261127-042151-2 (T7) | 60 | 1.39 -> 5.4 | 1.36 -> 5.5 | 0.124 -> 0.248 |
| 20261127-042221-3 / -4 / -5 (T7) | 60 | 1.30-1.40 -> 4.8 | 1.23-1.31 -> 4.9-5.2 | 0.11-0.13 -> 0.22-0.25 |

(|a| median 4,300-4,700 while the stick is held: the stick is not always fully pressed, so the from-rest minimum
scales with it, as on the PS4.) Step-ups in the 04:20-05:04 dumps were taken 0-4 % of the time with probes under 2 cm
and 21-80 % with 6-15 cm probes: the reason to expect b1 to matter most.

### 11.3 Fix D changes in the same commit (section 10's gap)

- Stage 2 (walking with no floor) first tries falling (free 2 / 6 / 12 cm below), then **straight down toward the
  floor** the floor check reported: 15 / 25 / 40 / 60 / 80 / 100 cm and floor - 2 cm, never further than 2 cm above
  the floor (FindFloor's sweep found nothing before it), each verified free with the same OverlapTest (capsule + 1 cm);
  the first free one: moved there, falling. Then the old search. Nothing free: "no free spot" as before.
- **Fix D waits while the stick pushes into the surfaces**: with the stick held, both stages need evidence (a
  start-penetrating move or a move pointing out of its surface) on at least 5 % of the window's stuck moves. The T8
  gap at (68192.5, -8387.4, 989.4) (between SV_Main_Farmhouse_Meshes_5 n (0.10, 0.92, 0.37), SV_Main_Building_25 n
  (-0.03, -1.00, -0.01) and SV_Main_Roof_19 n (0.18, -0.03, -0.98): a V-shaped slot under a roof, the floor 102.4 cm
  below on the farmhouse slope) had 0 of ~520 moves pointing out of a surface each time, and the user moved on by
  turning the stick; the 13 successful stage 1 unsticks of T8 had 30-100 % evidence. The trace's literal rules
  (auto-blocked, auto-nofloor) are unchanged. With the stick released stage 2 fires as before (dump 4's "standing
  in the air").

### 11.4 Running it (each one launch with the user's go; fix D off so (b) alone is judged)

| Test | extra-env.txt | Where / what |
|---|---|---|
| T10 (237, dev build) | `GOW3_DAN_TRACE=1`, `GOW3_DAN_MIN_STEP=1` | the raised broken slabs by the SV quay (`snag-raised-slabs-20261127.png`): from a stop and at full speed, several times each; the drain pipe / farmhouse corner. Start-up line `Dan minimum steps (fix (b)): on (GOW3_DAN_MIN_STEP=1: ...)`; F7 dumps; `dan_trace.py --compare` shows the N rows |
| T11 (60 lock) | same | same routine; from a stop over the slabs |
| T12 (237) | `GOW3_DAN_MIN_STEP=b1`, then `=b3`, then `=b2` (one per launch) | which sub-fix carries the effect |
| T13 (30 lock) | `GOW3_DAN_MIN_STEP=1` | nothing changes (no N rows); feel as stock |
| T14 (237, release) | `GOW3_DAN_MIN_STEP=1` | stairs, ledges, Scarecrow Fields: no new speed-ups or pops beyond a step |
