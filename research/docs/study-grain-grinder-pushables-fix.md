# Study: exact fixes for the Grain Grinder pull and the slow pushables at high FPS (2026-11-26)

Static analysis only: no launch, no build, no code or game-file edit. Parent: [study-npc-tick-rate.md](study-npc-tick-rate.md)
sections 3b / 3c. Pattern followed: E1 in [study-sword-hit-effects.md](study-sword-hit-effects.md) (`HIT_FX_ONCE_EDITS`,
`apply_edits`, `edited_asset` in `scripts/ue4_override.py`, `tests/test_ue4_hit_fx.py`). Research data, scripts and
outputs: `research-data/grain-grinder-fix-20261126/` (on D:): `scripts/edits_def.py` (the byte strings below),
`scripts/verify.py` (applies them in memory and re-disassembles, output `verify_out.txt`), `scripts/sim.py` (the slide
model, output `sim_out.txt`), eboot disassemblies `eboot0102_*.txt`. Tools reused: `kismet.py`, `pakindex.py`,
`dump_asset.py`, `name_grep.py` (debug-menu / fname research folders).

Status words: **confirmed** = read directly in the bytes / bytecode / eboot code; **found** = inferred from those.
Nothing here is fix built, run or verified. Game builds: 01.02 `E:\MediEvil\CUSA11227-0102`, 01.00
`C:\Users\Ty\MediEvil\Game Files\CUSA11227`. "FPS" is the game's tick rate (one world tick per frame in UE 4.21).

## Summary

- **Grain Grinder (01.02): one same-length edit, three byte strings in `BP_GrainGrinder.Update` (G1-G3), confirmed
  well-formed by re-disassembly.** The function's dead first statement (`ToBlades = (0,0,0)`, overwritten before any
  read) gives the room: the edited block computes `Decay = Multiplier x (DeltaTime x 30)` after the multiplier's
  decay, and both force multiplies read `Decay` instead of `this.Multiplier`. Impulse per tick =
  force x Multiplier x 30 x dt, so the pull per second is the 30-FPS one at every frame rate; the cannons' boost
  (`Multiplier`) and the inner / outer forces stay. Same disk size (0x22e) and memory size (0x38e), same number of
  object references (88), every statement after the block at its old offset, all jump targets on statement starts.
- **What it restores (found, model of the native slide, confirmed constants):** the build-up threshold and the
  build-up rate are exactly the 30-FPS ones at any FPS. Stock at 237 FPS the outer ring builds to the 1828.8 cm/s
  slide cap in 0.35 s (Dan walks 812): he cannot leave. Fixed: no build-up outside a cannon blast, as at 30 FPS; a
  cannon blast with Dan in the inner ring peaks at 469-517 cm/s at 30-237 FPS (stock 237: 1958). **One difference
  stays:** below the threshold the 30-FPS game "creeps" Dan by one tick's impulse per second (outer 32.7 cm/s); with
  per-frame impulses the native ground deceleration removes it within the frame, so the creep falls to 30/FPS of
  that (4.1 cm/s at 237). No per-frame impulse can give more creep without building up (section 1.6).
- **01.00 has a different grinder and no Blueprint fix (confirmed):** its `Update()` has no DeltaTime and its package
  imports no delta-time or float-multiply function. Fallback: a native gate (section 1.8). The 01.02 chunk layout
  matters too: pakchunk1 holds the old (01.00) grinder and map, pakchunk5 the new ones; the override must take the
  pakchunk5 copies (section 4).
- **Pushables: the PS4 per-frame velocity at any FPS, two same-length edits (P1, P2), one byte string pair each,
  identical in both builds (same .uexp), confirmed by re-disassembly.** What goes wrong at high FPS (found): only the
  speed. The friction step multiplies the old velocity by `0.0 - clamp(4 dt)`, so the speed is ~`20000 dt` per frame:
  300 cm/s up to ~63 FPS, 161 at 120, 135 at 144, **83 at 237**, and half-stick pushes are slower still (42 cm/s at
  237 vs 294 at 30). No overshoot (the move is traced one frame ahead and stops at hits), nothing gets stuck, the
  auto-release and push timers are dt-correct. P1 makes the acceleration's dt 1/30 (the study's proposal: full stick
  300 cm/s at every FPS); P2 does the same for the friction's dt, so every stick position gives exactly the 30-FPS
  speed. The move itself keeps the real dt.
- **Other per-tick devices (found):** book pedestals (most levels) and the Inside the Asylum `Slide_Pusher` push Dan
  each tick without dt: at 237 FPS a pedestal flings Dan off its top at ~950 cm/s (~1.8 m slide) instead of
  nudging him at 49 cm/s, and the Slide_Pusher reaches the slide cap in 0.14 s. The two Time Device devices'
  knockbacks are one-shot (not affected), but `BP_TD_SpinningDevice` **rotates its blades by a fixed 1.02 deg per
  tick**: 30.6 deg/s at 30 FPS, 242 deg/s at 237 (7.9x faster). Section 3.
- **Also found:** 01.02 adds an "FPS Lock" option (`SetFPSLock`: lock = `t.MaxFPS 30`, else `t.MaxFPS 60`) and its
  save default is unlocked. So PS4 players of 01.02 also ran up to 60 FPS, where the stock inner ring already builds
  up. The 30 in G1 is one float literal: 60.0 would reproduce the unlocked-60 behaviour instead (section 1.5).

Recommended: G1+G2+G3 (01.02) and P1+P2 (both builds), each behind its own switch like `GOW3_HIT_FX_ONCE`, one change
per launch. For the pedestals / Slide_Pusher / 01.00 grinder, decide between the per-device dt scaling (removes the
fling, weakens the repel to a creep of 6-8 cm/s at 237) and the native 30 Hz slide (section 1.8, exact for every
caller, a code change with its own design pass).

---

## 1. Grain Grinder

### 1.1 Which copy runs (confirmed bytes; which one the engine loads: found)

| Build | Pak | `Maps/Level_05_SF/BP/BP_GrainGrinder.uexp` | Logic |
|---|---|---|---|
| 01.00 | pakchunk1 | 20,223 B, sha1 `bd803c3a6555` | `Update()` without DeltaTime, no Multiplier; impulse `Normal(grinder - Dan) x force`. Map: Inner 4, Outer **1.2**, no cannons placed |
| 01.02 | pakchunk1 | the same 20,223 B file as 01.00 (and the 01.00 map) | as above |
| 01.02 | **pakchunk5** | 20,744 B, sha1 `a5f6a9be09a4` | `Update(DeltaTime)` with Multiplier / Decay (below). Map (pakchunk5): Inner 4, Outer **2**, 8 cannons |

01.02's pakchunk1 is the 01.00 chunk (17,156 entries both); pakchunk2-22 carry the patched levels. Which copy the
engine reads was not checked in the engine code. The user's threshold (~79 FPS) fits only the pakchunk5 pair (outer
2 x 0.5 x 32.66 = 32.7 per tick -> 2571.75 / 32.7 = 78.7 FPS); the pakchunk1 pair would give 65.6 FPS
(1.2 x 32.66 = 39.2), the mixes 39 or 131 FPS. The research tools (`pakindex.py`: last pak in sorted order wins) read
pakchunk5; `ue4_override.read_file` returns the **first** match (pakchunk1). Section 4.

### 1.2 The 01.02 Blueprint (confirmed, bytecode)

`Update(DeltaTime)`, called from ReceiveTick through the ubergraph (`Update(K2Node_Event_DeltaSeconds)`):

```
m0000 ToBlades = (0,0,0)                                   <- dead: ToBlades is assigned at m021f before any read
m001f Decay = 2.0
m0036 MulFF  = Multiply_FloatFloat(DeltaTime, Decay)        -> 2 dt
m0064 SubFF  = Subtract_FloatFloat(this.Multiplier, MulFF)
m0092 Clamp  = FClamp(SubFF, 0.5, 1.25)
m00c1 this.Multiplier = Clamp                               -> Multiplier decays 2/s to 0.5 (dt-correct)
m00dc if (DanInOuterCapsule || DanInInnerCapsule): ToBlades = RemoveZAndNormalize(grinder - Dan)
m0248   inner: MulFF2 = Multiply_FloatFloat(this.InnerAttractionForce, this.Multiplier); v = ToBlades x MulFF2
m02a4          Dan.SetInvoluntaryMotion(v, 0.0, false)      <- every tick, no dt
m02f3   outer: same with OuterAttractionForce (m034f)
```

Each `BP_GrainGrinderCannon` sets `CenterActor.Multiplier = 1.0` every tick while it is active (0.3 s after each
blast, `DisableCannon` timer; blasts every 2/4/6/8 s at random) and Dan is in its `PushDanArea`. So Multiplier is 0.5
normally and 1 - 2 dt during a blast (0.933 at 30 FPS, 0.992 at 237). Class default 10 (clamped to 1.25 on the first
tick). Instance `SF_GrainGrinder_Rotor_01_2` at (53481, 9539, 47), Inner 4, Outer 2, rotor 140 deg/s; 8 cannons on a
~5 m ring around it, 3.1-3.7 m up.

### 1.3 The native slide (confirmed in the 01.02 eboot; function roles found from the code shape)

- `BP_EntBase.SetInvoluntaryMotion`: impulse x `UNITS_TO_CM` 0.9525 x `FPS` 30 -> `SetInvoluntaryMove(.., duration,
  force, false)`.
- `SetInvoluntaryMove` 0x650ac0: refused if not forced and `+0x74d` (involuntary active) is set; otherwise
  **overwrites** the pending impulse (+0x774) with impulse x scale (+0x76c, 1.0), sets pending (+0x74e), timer
  (+0x770) = duration. One impulse per frame survives, whatever the call count.
- PerformMovement override 0x653b10: timer: `if timer > 0 { timer -= dt; active = 1 } else active = 0`; pending
  impulse x (+0x730 / +0x764 = 16 / 14 for Dan) added to the slide (+0x780) once; then the engine's PerformMovement.
- PhysWalking override 0x6514d0: the move uses `Velocity + slide` (0x6518f4-0x651953) and afterwards stores
  `Velocity = moved / dt - slide` (0x6520b0-0x6520ed): the slide is an additive term, Dan's own velocity stays clean.
- StartNewPhysics override 0x6510e0: after the engine's StartNewPhysics: `|slide| -= (on ground ? 2571.75 : 1714.5)
  x dt`, floor 0, then clamp to 1828.8 (+0x758). dt-correct.

Per frame: slide += impulse; Dan moves by (v + slide) dt; slide -= 2571.75 dt. With a per-frame impulse J: if
J <= 2571.75 dt the slide is back at 0 every frame and Dan creeps at J cm/s; otherwise the slide grows by
J - 2571.75 dt per frame, i.e. accelerates at FPS x J - 2571.75 cm/s^2 up to 1828.8.

### 1.4 The edit (confirmed: bytes, counts, re-disassembly)

File `Maps/Level_05_SF/BP/BP_GrainGrinder.uexp`, 01.02 pakchunk5 copy only. Function `Update`, bytecode at uexp
0xf1f, header memory 0x38e / disk 0x22e. All three old strings occur exactly once in that copy and zero times in the
pakchunk1 / 01.00 copy.

**G1**, statements d0x000-0x088 (m0x000-0x0dc, uexp 0xf1f-0xfa6), 136 bytes, 21 object references before and after:

```
old 0fc500000000c500000023000000000000000000000000
    0f6000000000600000001e00000040
    0f5c000000005c00000068a5ffffff0018000000006000000016
    0f5f000000005f00000068a2ffffff0158000000005c00000016
    0f5b000000005b00000068a6ffffff005f0000001e0000003f1e0000a03f16
    0f580000000158000000005b000000
new 0f6000000000600000001e00000040                                   Decay = 2.0            (kept bytes; now unused)
    0f5c000000005c00000068a5ffffff00180000001e0000004016             MulFF = Multiply_FloatFloat(DeltaTime, 2.0)
    0f5f000000005f00000068a2ffffff0158000000005c00000016             SubFF = Subtract_FloatFloat(this.Multiplier, MulFF)
    0f58000000015800000068a6ffffff005f0000001e0000003f1e0000a03f16   this.Multiplier = FClamp(SubFF, 0.5, 1.25)
    0f60000000006000000068a5ffffff015800000068a5ffffff00180000001e0000f0411616
                                                                     Decay = Multiply_FloatFloat(this.Multiplier,
                                                                             Multiply_FloatFloat(DeltaTime, 30.0))
    0b                                                               EX_Nothing
```

**G2**, inner force, statement d0x164 (m0x248, uexp 0x1083), operand `this.Multiplier` (EX_InstanceVariable 0x58) ->
local `Decay` (EX_LocalVariable 0x60), 5 bytes on disk / 9 in memory either way:

```
old 0f5e000000005e00000068a5ffffff0157000000015800000016
new 0f5e000000005e00000068a5ffffff0157000000006000000016
```

**G3**, outer force, statement d0x1cf (m0x2f3, uexp 0x10ee):

```
old 0f5d000000005d00000068a5ffffff0159000000015800000016
new 0f5d000000005d00000068a5ffffff0159000000006000000016
```

References: 0x18 DeltaTime, 0x58 Multiplier, 0x5c / 0x5f / 0x5b the multiply / subtract / clamp temporaries, 0x60
Decay (a float local of Update), imports -90 FClamp (`a6ffffff`), -91 Multiply_FloatFloat (`a5ffffff`), -94
Subtract_FloatFloat (`a2ffffff`); 30.0 = `0000f041`, 2.0 = `00000040`.

Verification (`verify_out.txt`): the edited uexp keeps its length (98 bytes differ, uexp 0xf20-0x1103); only `Update`
changes; it decodes to exactly 0x38e memory bytes from 0x22e disk bytes (header unchanged); (memory - disk) / 4 = 88
before and after; 26 statements before and after; the 20 statements from m0x0dc on keep their offsets (18 unchanged,
G2 / G3 change one operand); every goto / push_flow target (m0x38b, m0x2e5) is a statement start. Re-disassembled
block:

```
m00000 Decay = 2.0f
m00017 CallFunc_Multiply_FloatFloat_ReturnValue = Multiply_FloatFloat(DeltaTime, 2.0f)
m00041 CallFunc_Subtract_FloatFloat_ReturnValue = Subtract_FloatFloat(this.Multiplier, CallFunc_Multiply_FloatFloat_ReturnValue)
m0006f this.Multiplier = FClamp(CallFunc_Subtract_FloatFloat_ReturnValue, 0.5f, 1.25f)
m0009e Decay = Multiply_FloatFloat(this.Multiplier, Multiply_FloatFloat(DeltaTime, 30.0f))
m000db nop
m00248 CallFunc_Multiply_FloatFloat_ReturnValue2 = Multiply_FloatFloat(this.InnerAttractionForce, Decay)
m002f3 CallFunc_Multiply_FloatFloat_ReturnValue1 = Multiply_FloatFloat(this.OuterAttractionForce, Decay)
```

Why this shape: the only free room is the dead 23-byte statement (2 references), and every non-nested layout of
"decay, clamp, store, scale by 30 dt" needs 22 references in 135 bytes against the block's 21 in 136. Two forms the
game's own bytecode does not use are therefore needed: a math call as a call argument (one level, in the `Decay`
statement) and an instance variable assigned straight from a call (`this.Multiplier = FClamp(..)`). Both are plain
Kismet VM semantics [UE 4.21, from memory, not checked in source here]: a native math thunk reads each parameter with
`Stack.Step` into its own local, so an argument that is itself `EX_CallMath` writes its result there; `EX_Let`
evaluates the target's address first and the value into it. The game does nest other expressions in arguments
(e.g. `Subtract_FloatFloat(0.0f, switch(..) {..})` in `BP_df_character`). The trailing EX_Nothing follows the
debug-menu and E1 edits.

### 1.5 Pull per tick vs deceleration per tick (found; `sim.py`, constants confirmed)

Impulse added to the slide per tick = force x Multiplier x 32.657 (stock) or x 32.657 x 30 dt (fixed); deceleration
removed per tick = 2571.75 / FPS. "creep" = no build-up, Dan drifts at that speed; "builds" = slide acceleration,
time to exceed Dan's walk (812 cm/s, he can no longer walk out) and to reach the 1828.8 cap.

| Case | FPS | decel / tick | stock impulse / tick | stock result | fixed impulse / tick | fixed result |
|---|---|---|---|---|---|---|
| outer ring, M 0.5 | 30 | 85.7 | 32.7 | creep 32.7 | 32.7 | creep 32.7 |
| | 60 | 42.9 | 32.7 | creep 32.7 | 16.3 | creep 16.3 |
| | 79 | 32.6 | 32.7 | threshold | 12.4 | creep 12.4 |
| | 120 | 21.4 | 32.7 | builds 1347 cm/s^2, 812 in 0.60 s | 8.2 | creep 8.2 |
| | 144 | 17.9 | 32.7 | builds 2131, 812 in 0.38 s | 6.8 | creep 6.8 |
| | 237 | 10.9 | 32.7 | builds 5168, 812 in 0.16 s, cap 0.35 s | 4.1 | creep 4.1 |
| inner ring, M 0.5 | 30 | 85.7 | 65.3 | creep 65.3 | 65.3 | creep 65.3 |
| | 60 | 42.9 | 65.3 | builds 1347 | 32.7 | creep 32.7 |
| | 120 | 21.4 | 65.3 | builds 5266 | 16.3 | creep 16.3 |
| | 237 | 10.9 | 65.3 | builds 12908, cap 0.14 s | 8.3 | creep 8.3 |
| outer ring, cannon (M 1 - 2 dt) | 30 | 85.7 | 61.0 | creep 61.0 | 61.0 | creep 61.0 |
| | 60 | 42.9 | 63.1 | builds 1216 | 31.6 | creep 31.6 |
| | 237 | 10.9 | 64.8 | builds 12777 | 8.2 | creep 8.2 |
| inner ring, cannon | 30 | 85.7 | 121.9 | builds 1086, 812 in 0.75 s | 121.9 | builds 1086, 812 in 0.75 s |
| | 60 | 42.9 | 126.3 | builds 5005 | 63.1 | builds 1216 |
| | 120 | 21.4 | 128.5 | builds 12842 | 32.1 | builds 1282 |
| | 237 | 10.9 | 129.5 | builds 28126 | 16.4 | builds 1314 |

Impulse per second: stock 32.7 x FPS (outer), fixed 980 at every FPS (= the 30-FPS value). A cannon blast (0.3 s,
then the multiplier's 0.25 s decay) with Dan standing in the inner ring: peak slide / distance towards the blades in
1 s = 469 cm/s / 313 cm at 30 FPS; stock 60: 1929 / 1568, stock 237: 1958 / 1858; fixed 60 / 120 / 237: 492 / 328,
506 / 336, 517 / 345. Dan walking out of the outer ring for 2 s (no cannon): 30 FPS 15.6 m out; stock 90 FPS 8.3 m,
stock 120+ pulled in (-8.5 to -17.7 m); fixed 15.6-16.2 m at every FPS. During a blast the fixed per-tick pull is up
to 6% stronger than at 30 FPS only because Multiplier is 1 - 2 dt (0.992 at 237 vs 0.933): a decay-rate rounding,
which makes the blast's build-up 12-21% faster (1216-1314 vs 1086 cm/s^2) and its peak up to 10% higher.

Alternative target: 01.02's options menu has "FPS Lock" (`OverbiteGameInstance.SetFPSLock`: locked runs `t.MaxFPS 30`,
unlocked `t.MaxFPS 60`); the save class default leaves it unlocked (`BP_OverbiteSaveGame` CDO has no `FPSLock`, so
false) [found]. With G1's `0000f041` (30.0) replaced by `00007042` (60.0) the fixed game behaves like stock 01.02 at
60 FPS at every frame rate (inner ring builds at 1347 cm/s^2, as on an unlocked PS4); at 60 FPS that variant is a
no-op. The 01.02 retune (baseline Multiplier 0.5, pedestals only repelling from on top with force 1.5 instead of 2.5)
fits designers who tested at 60 [inferred]. The request asked for 30; the doc's numbers use 30.

### 1.6 The creep difference, and why no per-frame impulse fixes it (found)

Below the threshold the 30-FPS game gives the slide one whole 1/30 s frame before the deceleration removes it, so Dan
drifts at the impulse's value (outer 32.7 cm/s, 4% of his walk). At FPS f a per-frame impulse J leaves a creep of J
only while J <= 2571.75 / f; anything larger builds up. At 237 the largest creep any per-frame impulse can give
without building is 10.9 cm/s. So the creep can only be matched by changing the native slide (section 1.8 B). For the
grinder it matters little (the dangerous cases are build-ups, matched exactly); for the pedestals it is their whole
effect (section 3).

### 1.7 Risks

- Nested call / direct instance assignment: not used anywhere in the game's bytecode (75 disassemblies searched).
  VM-legal by design, but the first launch is the proof. Failure mode if wrong: a crash or a script error when Dan
  enters the grinder area, not at boot (Update runs only while the grinder ticks, but the package loads with SF).
- The wrong copy: building the edit from `read_file` (pakchunk1) fails the match (ValueError, the switch reports "not
  available"), not silently. Shipping only the .uexp while the engine pairs it with another .uasset would crash on
  load; ship both (section 4).
- Gameplay: the creep at 60+ FPS is weaker than at 30 (16.3 cm/s at 60, 4.1 at 237); the inner ring no longer builds
  up at 60 (it does on stock 01.02 at 60). A player standing still in the outer ring is no longer slowly drawn in.
- The cannon blast's pull is up to 6% stronger than at 30 FPS (build-up 12-21% faster; decay rounding, above).

### 1.8 01.00, and native alternatives

01.00 `Update()` (confirmed): `ToBlades = Normal(grinder - Dan)` (3-D, not flattened), impulse = ToBlades x force,
no Multiplier, no parameter. Its package imports only `K2_GetActorLocation`, `EqualEqual_ObjectObject`,
`Multiply_VectorFloat`, `Normal`, `Not_PreBool`, `Subtract_VectorVector`, `PrintString`: no delta time is reachable
from `Update` and the ubergraph (which has `K2Node_Event_DeltaSeconds`) has no float math to pass it on. A same-length
Blueprint fix is not possible (found); an asset writer that adds imports / changes export sizes would be. Per tick in
01.00: outer 1.2 x 32.66 = 39.2 (builds above 65.6 FPS), inner 130.6 (builds at any FPS, also at 30).

Native options (code in the runtime, per build, `src/*_hook.h` style mid-function stubs):

- **A. Caller-keyed gate (the requested fallback).** In the `SetInvoluntaryMove` exec thunk (01.02 0x660ea0, impl
  0x650ac0), when `Duration == 0` and `Force == false`, look at the Kismet frame chain: `Stack` is
  `BP_EntBase.SetInvoluntaryMotion`'s frame, `Stack.PreviousFrame->Node` the calling UFunction. If that is
  `BP_GrainGrinder_C.Update` (or `Interactive_Book_Pedestal_C.RepelDan`, `Slide_Pusher_C.RepelDan`), scale the impulse
  by 30 x dt (the world's DeltaTimeSeconds, or the PerformMovement dt of the previous frame). Resolve the UFunction
  pointers once by name (FName compare on Node and its outer class). Needs the FFrame layout and per-build addresses;
  01.00 addresses not taken. Same result as the Blueprint edit (creep included).
- **B. 30 Hz slide (exact for every caller).** Keep a time accumulator per movement component in the PerformMovement
  override (0x653b10). Add the pending impulse and apply the deceleration (2571.75 or 1714.5 x 1/30) only when the
  accumulator crosses a 1/30 s boundary; skip the per-frame deceleration in 0x6510e0 and in the second deceleration routine 0x651300 (caller not traced). The slide then stays
  constant for a whole 1/30 s window, as on the PS4, so threshold, build-up **and creep** match at any FPS, for the
  grinder, pedestals, Slide_Pusher, knockbacks and both builds, with no asset edit. Costs: knockbacks start up to
  33 ms late; a pending impulse is overwritten by a later call in the same window (on the PS4 only within one frame),
  e.g. a hit knockback while standing in the grinder ring could be lost (keep the larger or the forced one); NPCs
  using the same component change too. Needs its own design pass and A/B.
- Rejected: a duration > 0 instead of 0.0 (one 5-byte literal): the refusal flag is computed one frame late, so at 30
  FPS only every second call would be accepted, and Dan's non-forced knockbacks would be refused in the ring.

## 2. Pushables

### 2.1 Mechanism (confirmed, bytecode; both builds use the same file)

`OVERBITE/Content/Blueprints/InteractiveProps/PushableObjects/BP_SplinePushableObjectComponent.uexp`, pakchunk0,
18,584 B, sha1 `21ea4cd90b43` in 01.00 and 01.02. `UpdateMovement` (bytecode at uexp 0xaf9, memory 0xc55 / disk
0x771), every tick while Dan pushes towards the object:

```
m0068 RV1 = GetWorldDeltaSeconds(self)
m00b2 c   = FClamp(Friction(4) x RV1, 0, 1)
m010f Velocity = Velocity x (0.0 - c)                  <- the old velocity is almost discarded (and sign-flipped)
m0187 MovementInput normalised if longer than 1        (analog: Dan's ProcessMovementInput -> AddPushInput(dir, axis))
m0270 RV4 = GetWorldDeltaSeconds(self)
m02a3 Velocity += MovementInput x Acceleration(20000) x RV4, clamped to MaxSpeed 300
      spline: owner moved to the spline point nearest to location + Velocity x real dt; free: TestNextLocation
      (one-frame trace ahead, stops at hits) then SetActorLocation(location + NewVelocity x real dt)
m0219 MovementInput = 0 at the end of every pushing frame
```

Fixed point per frame: V = 20000 x s x dt / (1 + 4 dt) (s = stick 0-1), clamped to 300. Defaults from
`BP_PushableComponentBase` (Friction 4, MaxSpeed 300, Acceleration 20000); no instance overrides in SF / SV / HM / AG
(study-npc-tick-rate.md 3c). Placed in HM, SF, SV, AG and GY2 gameplay maps (`name_grep`).

What goes wrong at high FPS (found): only the speed, and Dan's push animation and the push sound's RTPC follow it
(`UpdatePushData` -> `SetPushForwardMovementSpeed(-normal . Velocity)`, `Velocity_PushBlock`). No overshoot (the move
is the velocity x dt along the spline or a traced one-frame step), no stuck state (the auto-release needs
|Velocity| ~ 0 plus no input; the engage / hit / release timers subtract GetWorldDeltaSeconds).

| FPS | stock, full stick | stock, half | stock, 0.3 | P1 only: full / half / 0.3 | P1+P2: full / half / 0.3 | alt (1.0 literal): full / half / 0.3 |
|---|---|---|---|---|---|---|
| 30 | 300 | 294 | 177 | 300 / 294 / 177 | 300 / 294 / 177 | 300 / 300 / 300 |
| 60 | 300 | 156 | 94 | 300 / 300 / 188 | 300 / 294 / 177 | 300 / 300 / 300 |
| 120 | 161 | 81 | 48 | 300 / 300 / 194 | 300 / 294 / 177 | 300 / 300 / 300 |
| 144 | 135 | 68 | 41 | 300 / 300 / 195 | 300 / 294 / 177 | 300 / 300 / 300 |
| 237 | **83** | 42 | 25 | 300 / 300 / 197 | 300 / 294 / 177 | 300 / 300 / 300 |

(cm/s; P1+P2 also reaches its speed in one frame from rest at every FPS, as at 30.)

Is 1/30 right? Yes for the PS4 result: the per-frame velocity is then the 30-FPS one, and the move uses the real dt,
so the speed is the 30-FPS speed. A dt-correct form exists (alt: the `0.0` literal becomes `1.0`, an Euler step of
dV/dt = -4V + 20000 s, terminal 5000, clamped 300; reaches 300 in ~17 ms at 237), but it changes the analog feel: any
stick tilt above ~6% pushes at full speed, where the 30-FPS game scales with the stick below ~51%. Not recommended.

### 2.2 The edits (confirmed: bytes, counts, re-disassembly)

Each original statement `RV = GetWorldDeltaSeconds(self)` (31 disk / 51 memory bytes, 5 references: EX_Let, the
local, `Default__GameplayStatics`, the context's return property, the function) becomes `RV = 1/30` (15 / 23, 2),
a dead copy into the multiply temporary that the next arithmetic statement overwrites (15 / 27, 3) and one EX_Nothing
(1 / 1). 1/30 = 0.033333335 = `8988083d`.

**P1** (acceleration), statement d0x18c (m0x270, uexp 0xc85):

```
old 0f8d000000008d000000192070ffffff0b0000008d0000001c99ffffff1716
new 0f8d000000008d0000001e8988083d 0f8f000000008f000000008d000000 0b
    RV4 = 0.033333335            MulFF_RV1 = RV4 (overwritten at m0x2a3)   nop
```

**P2** (friction), statement d0x048 (m0x068, uexp 0xb41):

```
old 0f8a000000008a000000192070ffffff0b0000008a0000001c99ffffff1716
new 0f8a000000008a0000001e8988083d 0f8e000000008e000000008a000000 0b
    RV1 = 0.033333335            MulFF_RV = RV1 (overwritten at m0x0b2)    nop
```

Alternative (not recommended), statement d0x0af (m0x10f, uexp 0xba8): `0f900000000090000000687dffffff1e00000000008400000016`
-> `0f900000000090000000687dffffff1e0000803f008400000016`.

Verification (`verify_out.txt`, both builds): one match each, length kept (32 bytes differ, uexp 0xb4b-0xca3), only
`UpdateMovement` changes, decoded memory 0xc55 = header, (memory - disk) / 4 = 313 before and after, 105 -> 109
statements, the statements after each edit at their old offsets (95 of 98 after m0x0b2 unchanged, the other three are
P1's own), all jump targets on statement starts. Only the other two GetWorldDeltaSeconds calls in the function (the
spline look-ahead and the move) keep the real dt; `TestNextLocation` keeps its own.

Risks: low. Standard statement forms only (EX_Let of a float constant / local, EX_Nothing). The imports stay in the
package unused. Pushables move exactly as at 30 FPS, so a puzzle timed around the slow high-FPS speed does not exist
to break.

## 3. Other per-tick devices (found; bytecode confirmed, effect from the slide model)

| Device | Where | Per tick | Effect 30 FPS | Effect 237 FPS, stock | Same fix? |
|---|---|---|---|---|---|
| `Interactive_Book_Pedestal.RepelDan` (01.02) | every level (SF has 6) | while Dan stands **on** the pedestal's box (80 x 80 cm top): horizontal push 1.5 x 32.66 = 49.0 cm/s, no dt | creep 49 cm/s: slides off in ~1 s | builds 9040 cm/s^2: leaves the top after 0.11 s at ~950 cm/s and slides ~1.8 m more (a fling). 60 FPS: builds 367, leaves at ~150 cm/s | dt scaling removes the fling but leaves a 6 cm/s creep (Dan can stand on it); exact only with native B |
| same, 01.00 | | whenever Dan is inside the repel collision and not reading, force 2.5 -> 81.6 cm/s | creep 82 | builds ~16,780 cm/s^2 | as above |
| `Slide_Pusher.RepelDan` (same file both builds) | Inside the Asylum (`Level_10_IA`) gameplay map, 1 instance, RepelForce 2.0 | while Dan overlaps it, push away from `PushFrom`, 65.3 cm/s | creep 65 | builds 12,908 cm/s^2, cap in 0.14 s | as the pedestal |
| `BP_RotatingWheels` | The Time Device (`Level_20_TD`) | knockback (40 x 32.66) only on a wheel's begin-overlap; tick rotates the wheels by -135 deg/s x dt | - | **not affected** | - |
| `BP_TD_SpinningDevice` | The Time Device, 1 instance | knockback only on begin-overlap with a 1 s cooldown (not affected); **but the tick adds `RotationSpeed_Mid/Top` (1.02 / -1.02 deg yaw, instance values) every tick with no dt** (both builds) | 30.6 deg/s | **242 deg/s (7.9x)**; 60 FPS 61 deg/s | a different fix: scale the rotator by 30 dt (needs a free statement and a rotator-multiply import; not checked) |

Not per tick (from the audit in study-npc-tick-rate.md): `CH_BoilerGuard.StartFiring`, `BP_RotatingObstacle4Blade`,
`BP_RollingBoulderEx.TriggerKnockback`, Dan's and the NPC controllers' hit knockbacks (one call per event). A full
audit of `K2_Add*Rotation` / `K2_Add*Offset` per tick without dt across all tickers was not done; the spinning device
suggests more such devices exist.

## 4. Implementation notes (for when this is approved)

- `scripts/ue4_override.py`: `GRAIN_GRINDER_EDITS` = [G1, G2, G3] as three single-variant entries (01.02 only; on
  01.00 the switch reports "not available"); `PUSHABLE_EDITS` = [P1, P2] (one variant, both builds). Byte strings as
  in `research-data/grain-grinder-fix-20261126/scripts/edits_def.py`. Switches like `GOW3_HIT_FX_ONCE` (e.g.
  `GOW3_GRINDER_DT=1`, `GOW3_PUSHABLE_DT=1`), off by default until run.
- The grinder lives in a pak mounted at `../../../OVERBITE/Content/`, so its in-pak name is
  `Maps/Level_05_SF/BP/BP_GrainGrinder.uexp` while the override pak (mount `../../../`) needs
  `OVERBITE/Content/Maps/Level_05_SF/BP/BP_GrainGrinder.uexp`. `read_file` returns the first pak's (pakchunk1, the
  01.00 copy) - read the copy from the last pak in sorted order that has it (pakchunk5, the `pakindex.py` rule), and
  put that copy's `.uasset` unchanged into the override next to the edited `.uexp` so both come from one version.
  The pushable component is in pakchunk0 (mount `../../../`), names as in E1.
- Tests (pattern of `tests/test_ue4_hit_fx.py`): same-length variants, count 1; synthetic apply; real files: the
  grinder edit applies to the 01.02 pakchunk5 copy and to nothing else, exactly 98 bytes change, all within uexp
  0xf20-0x1103; the pushable edit applies to both builds, 32 bytes within uexp 0xb4b-0xca3.
- Patch map: a card per edit (`patchmap.py` workflow), invariants: the grinder edit needs the pakchunk5 pair; the
  pushable edit leaves the move's dt real.

## 5. How to test (each launch needs the user's go; one change per launch)

Grain Grinder, Scarecrow Fields: the large rotor `SF_GrainGrinder_Rotor_01_2` at world (53481, 9539, 47), ringed by
eight corn cannons ~5 m out and 3-4 m up (the pushable hay bale below is ~160 m away and ~20 m lower).

1. Baseline, stock, cap 72 (then 90): at 72 Dan walks out of the outer ring (pakchunk5 pair live; with the pakchunk1
   pair he would be stuck already at 72), at 90 he does not.
2. Fixed, cap 237: stand still at the outer edge: Dan is barely drawn in (~4 cm/s), walking out is free. Walk into
   the inner ring and wait for a cannon blast (they fire every 2-8 s, 0.3 s each): Dan is shoved ~3.5 m towards the
   blades, as at 30 FPS, and can walk back out after the blast. Without a blast the inner ring lets him go.
3. Fixed, cap 60 (and the 30-FPS lock, if available): the same as at 237 within a few percent; at 30 the fixed game
   equals stock.
4. Watch for a script error / crash when entering the area (section 1.7). The fix is off-path for every other level.

Pushables (P1+P2): the SF hay bale `HayBale_18` at (49777, -6187, -1987), the low area next to book pedestal
`Interactive_Book_Pedestal5_5` (~7 m away); alternatives: the 10 pushables in the Sleeping Village. Push the bale a
fixed stretch with the stick fully forward at 237 and at 60: same time (~3.3 s per 10 m) at both; stock 237 takes
3.6x longer. Then half stick: ~294 cm/s at both rates (stock 237: 42). Dan's push animation should play at full
speed at 237.

Book pedestal (only if the pedestal fix is chosen): jump onto a pedestal's top at 237: stock flings Dan ~2 m;
fixed: he is no longer pushed off quickly (the creep caveat).

## 6. Open questions

1. Which pak copy the engine loads for duplicated files in 01.02 (pak order rule not read in the eboot); the user's
   ~79 FPS threshold and test 1 above decide it.
2. Target 30 or 60 (FPS Lock) for the grinder: one float.
3. Pedestal / Slide_Pusher / 01.00 grinder: per-device dt scaling, native A, or native B (30 Hz slide).
4. The spinning device and a full audit of per-tick transforms without dt.

## Grinder fix run (2026-11-26, commit `236bfa2`, `GOW3_GRINDER_FIX=1`, target 60 FPS)

The user, Scarecrow Fields (POI Barn): "the grain grinder fix works, it feels the same at 240 and 60 FPS, the cannons
still push him". The edited Blueprint loads (pakchunk5's copy is the live one). Status: run (the user).

## Pushables fix run (2026-11-26, `GOW3_PUSHABLE_FIX=1`)

The user, the hay bale next to the Scarecrow Fields Barn: "the fix works on the hay bales". Status: run (the user).

**Defaults (2026-11-26):** the user tested both at 30, 60 and 237 FPS (bales and grinder the same at each). Both are
launcher Performance patches, on by default: "Grain Grinder at any frame rate" (`perf_grinder_fix`) and "Pushable
objects at any frame rate" (`perf_pushable_fix`). The spline pushables are in Level_04_GY2, 03_HM (the Hilltop
Mausoleum's "on the rails" push, slow before: the user), 05_SF, 08_SV and 09_AG; Slide_Pusher only in Level_10_IA;
Level_20_TD uses another pushable class (not covered).
