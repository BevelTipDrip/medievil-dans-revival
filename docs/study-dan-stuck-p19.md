# Study: Dan stuck in level geometry at 237 FPS (P19, 2026-11-26)

Static analysis only: no launch, no build, no code edit. Builds: 01.02 (`out/eboot.elf`, image offsets = vaddr) and
01.00 (`research-data/fname-research-20261122/image_0100.bin`); XML patch addresses add 0x400000. Scripts and
disassembly dumps: `research-data/dan-stuck-research-20261126/` (on D:; `dscan.py` first, then `refs.py`,
`vtdiff.py`, `map0100.py` (01.02 -> 01.00 masked byte search), `cmp0100.py` (layout + rip targets in both builds)).
Builds on [study-physics-ai-tick.md](study-physics-ai-tick.md) section 5, [study-npc-tick-rate.md](study-npc-tick-rate.md)
3b / 3d and [study-sword-hit-effects.md](study-sword-hit-effects.md) 1.4.

Status words: **confirmed** = read in the eboot code here (01.02; 01.00 has the same instruction layout, matched by a
masked byte search with one hit per function); **found** = arithmetic or reasoning on top of confirmed code, not yet
seen in a run. **Fix B (`GOW3_DEPEN_MIN_MOVE`) and the Dan state trace S1 (`GOW3_DAN_TRACE`): fix built `f87f511` (section 8);
trace run 2026-11-26 (ten dumps, section 9). Fix D (`GOW3_DAN_UNSTICK`) and the trace's new triggers: fix built `5bafe27`
(section 9); run T8 2026-11-27, the user: Dan no longer gets stuck (section 10). Fix (b) (`GOW3_DAN_MIN_STEP`, the 30 FPS
minimum step-up probe, stand-off and move from rest) and fix D's downward search / stick guard: fix built `16b1d36`
(section 11); run T10: b3 fine, b1 juddered on stairs; b1 redesigned as a retry after a rejected step-up: fix built
(section 12); not run.**

The report (P19, plan-work-queue.md): the third wedge on the Sleeping Village level, fighting next to a wall, Dan
between a door frame and a drain pipe, frame times flat. The screenshot (`...Screenshot 2026.11.25 - 01.41.10.82.jxr`,
read here as a PNG) shows Dan on the raised stone kerb in front of an arched door, his sword sparking on the stone
arch, the drain pipe's spout sticking out at knee height on his right, a wooden post behind the pipe. No enemy in
view at that moment.

## Summary

1. **Dan does not move through stock UE 4.21 code alone.** `UOBCharacterMovementComponent` (the game's CMC, vtable
   0x4ec97e0 in both builds) overrides PhysWalking, PhysFalling, PhysFlying (all add the game's slide vector),
   StartNewPhysics (slide deceleration), TickComponent (involuntary impulses) and **MoveUpdatedComponentImpl**: every
   move of Dan is swept once per registered "custom collider" (Dan registers his root capsule 96/50 and
   `PlayerCollision` 96/25) by resizing the root capsule, sweeping with the game's own copy of
   `UPrimitiveComponent::MoveComponentImpl`, and committing the shortest result [confirmed]. Penetration resolution,
   step-up, floor finding and MoveAlongFloor are stock 4.21 [confirmed].
2. **The frame-rate-dependent step that keeps Dan in a wedge is `ResolvePenetrationImpl`'s last fallback**, as
   suspected: (iv) sweeps by MTD + *this frame's attempted move*. In a two-surface wedge the stuck path keeps Dan's
   velocity (OnCharacterStuckInGeometry sets bJustTeleported), so the attempted move is 812 cm/s x dt:
   **27 cm at 30 FPS, 3.4 cm at 237**. At 30 FPS (iv) moves in the stick's direction with a small MTD tilt; at 237 the
   MTD dominates the direction and (iv) degenerates into the MTD sweep (ii) that already failed. It is the only branch
   that uses the player's input [confirmed code, found effect].
3. **The wedge is tighter at 237 FPS before it is entered.** Every blocked sweep is pulled back by
   `PullBackHit`: 1 cm for moves of 10 cm or more, 0.1 x the move for 1-10 cm, 0.1 cm below that [confirmed in the
   game's sweep copy]. Pushing into a corner leaves Dan ~1 cm off each surface at 30 FPS and 0.1-0.34 cm at 237. The
   MTD sweeps (ii)/(iii) of a short MTD (< 1 cm) fail when another surface lies within 0.1 cm along the MTD, so the
   smaller standoff also starves the other fallbacks [found].
4. Further frame-rate-dependent steps ranked below: step-up probes 8x shorter (MaxStepHeight 100 > capsule
   half-height 96, the pipe spout and kerb are step-up candidates), restart-from-rest moves scaling with dt^2,
   per-tick involuntary pushes (book pedestals, 28 references in the Sleeping Village) that accumulate above ~52 FPS.
   The wall knock-back while swinging is time-gated (one per >= 0.2 s) and dt-correct: not amplified at 237. Enemy
   capsules cannot push Dan (no pawn pushing in the CMC; NPC moves are swept).
5. **Recommendation: build the Dan state trace (S1, section 6) first**, then the native minimum-move patch for
   fallback (iv) (fix B) and, as a separate launch, `p.MoveIgnoreFirstBlockingOverlap=1` (fix A). Fix B is the only one
   that removes the confirmed frame-rate dependence; fix A is frame-rate independent help. The unstick net (fix D) only
   if both fail.

Side finding for P18 [confirmed]: the custom-collider move calls `UCapsuleComponent::SetCapsuleSize(..., true)` six
times per Dan move (two per collider, two to restore), each with `UpdateBodyScale` (a PhysX shape update under the
scene write lock) and an overlap update. That is a per-move cost on the game thread, x FPS.

---

## 1. What moves Dan (eboot map)

### 1.1 Functions [confirmed; 01.00 by masked search, same layout]

| Function | 01.02 | 01.00 | Notes |
|---|---|---|---|
| `UMovementComponent::SafeMoveUpdatedComponent` (FQuat) | 0x1edadb0 | 0x1ed8130 | flags \|= 0xC (NeverIgnoreBlockingOverlaps \| DisableBlockingOverlapDispatch) unless `p.MoveIgnoreFirstBlockingOverlap`; cvar read at +0x5e: `cmp dword [rip], 0` -> 0x5bffd20 (01.00 0x5bffce0); then `ResolvePenetration` and a retry of the original move |
| SafeMove (FRotator) / SlideAlongSurface (two inlined SafeMoves) | 0x1edabc0 / 0x1edb460 | 0x1ed7f40 / 0x1ed87e0 | same cvar test |
| `UMovementComponent::GetPenetrationAdjustment` | 0x1edaf50 | 0x1ed82d0 | Normal x (depth > 0 ? depth : 0.125) + \|PenetrationPullbackDistance\| (0x56078f0 = 0.125, both builds), then ConstrainDirectionToPlane |
| `UCharacterMovementComponent::GetPenetrationAdjustment` (vtable +0x478) | 0x1ea1e00 | 0x1e9f180 | super, then clamp to MaxDepenetrationWithGeometry (+0x2d0 = 500) or WithPawn (+0x2d8 = 100) when the hit actor is a pawn (proxy values +0x2d4 = 100, +0x2dc = 2) |
| `UMovementComponent::ResolvePenetrationImpl` | 0x1edafc0 | 0x1ed8340 | the four branches, section 2 |
| `UCharacterMovementComponent::ResolvePenetrationImpl` (vtable +0x480) | 0x1ea1f80 | 0x1e9f300 | super, `bJustTeleported \|= result` (byte +0x3b3 bit 5) |
| `UCharacterMovementComponent::MoveAlongFloor` (+0x830) | 0x1ea81c0 | 0x1ea5540 | stock: SafeMove(ramp delta); start-penetrating -> HandleImpact, SlideAlongSurface, still penetrating -> OnCharacterStuckInGeometry; blocking -> StepUp (+0x6c8) or slide |
| `UCharacterMovementComponent::OnCharacterStuckInGeometry` (+0x838) | 0x1ea8100 | 0x1ea5480 | sets bJustTeleported. Its warning counter (+0x2c0 / +0x2c4) is dead: `p.CharacterStuckWarningPeriod` (0x56078dc) is **-1.0** in both builds |
| `UCharacterMovementComponent::StepUp` (+0x6c8) | 0x1eaef20 | 0x1eac2a0 | MaxStepHeight at +0x194 |
| `UCharacterMovementComponent::StartNewPhysics` (+0x608) | 0x1ea1bc0 | 0x1e9ef40 | mode switch: Walking +0x7f8, NavWalking +0x800, Falling +0x708, Flying +0x808, Swimming +0x810, Custom +0x818 |
| UOB `PhysWalking` (+0x7f8) | 0x6514d0 | 0x64f1f0 | stock + slide: MoveVelocity = Velocity + Slide (+0x780) unless paused (+0x750); after the move `Velocity = (Loc - OldLoc) / dt - Slide` (0x652096 / 0x64fdb6) |
| UOB `PhysFalling` (+0x708) / `PhysFlying` (+0x808) | 0x652380 / 0x653620 | 0x6500a0 / 0x651340 | same slide treatment |
| UOB `StartNewPhysics` (+0x608) | 0x6510e0 | 0x64ee00 | super, then slide -= GroundDecel (+0x75c, 2571.75) or AirDecel (+0x760, 1714.5) x dt |
| UOB `TickComponent` (+0x320) | 0x653b10 | 0x651830 | duration timer (+0x770) -= dt; pending impulse (+0x774, flag +0x74e) added once: slide += impulse x 16 (+0x730) / CustomMass (+0x764, Dan 14); then UCMC tick |
| UOB `MoveUpdatedComponentImpl` (+0x470) | 0x653cb0 | 0x6519d0 | custom colliders, 1.2 |
| game copy of `MoveComponentImpl` (sweep, no commit) / commit | 0x64d470 / 0x64ec60 | 0x64b190 / 0x64c980 | `ShouldIgnoreHitResult` copy at 0x64e5b0: honours flag 4, tolerance **hard-coded 0.0** (0x3c56f68) |
| UOB `RegisterCustomColliders` impl / exec | 0x650d60 / 0x6609e0 | 0x64ea80 / 0x65e700 | sets +0x74c = 1 |
| `SetInvoluntaryMove` exec (pair slot 0x4ece9d0, both builds) | 0x660ea0 | 0x65ebc0 | |
| `AActor::K2_TeleportTo` exec (pair 0x5116fe0 / 0x5116a60) | 0x28430a0 | 0x28402e0 | for fix D |
| UCMC ctor / UOB ctor | 0x1e9a8a0 / 0x6616f0 | 0x1e97c20 / 0x65f410 | UCMC vtable 0x51691a8 (01.00 0x5168c28); UOB vtable **0x4ec97e0 in both** (slot values checked: each points at the mapped function) |

Cvar globals: `p.MoveIgnoreFirstBlockingOverlap` 0x5bffd20 (01.00 0x5bffce0) = 0; `p.PenetrationPullbackDistance`
0x56078f0 = 0.125 and `p.PenetrationOverlapCheckInflation` 0x56078f4 = 0.1 (both builds); `p.InitialOverlapTolerance`
0x5bffda8 = 0, read only by the engine's MoveComponentImpl (0x1ee2000 / 01.00 0x1edf380), **not by Dan's sweep copy**.

Defaults (UCMC ctor 0x1e9a8a0) [confirmed]: MaxSimulationTimeStep 0.05 (+0x2c8), MaxSimulationIterations 8
(+0x2cc), MaxDepenetrationWithGeometry 500, ...AsProxy 100, WithPawn 100, ...AsProxy 2. Dan's asset
(`BP_df_character` `CharMoveComp`) overrides none of these; MaxStepHeight 100, MaxWalkSpeed 812, MaxAcceleration 15000
(the Blueprint sets 5120 / 10000 at run time), root capsule `CollisionCylinder` (OBCapsuleComponent) half-height 96,
radius 50 [asset].

Object offsets used below (UCMC / UOB): UpdatedComponent +0xf0, UpdatedPrimitive +0xf8, MoveComponentFlags +0x100,
Velocity +0x104, CharacterOwner +0x188, MaxStepHeight +0x194, MovementMode +0x1a8, Acceleration (input) +0x264,
CurrentFloor +0x318 (flags; FloorDist +0x31c; HitResult +0x328), bJustTeleported +0x3b3 bit 5, custom colliders on
+0x74c, impulse pending +0x74e, paused +0x750, duration +0x770, pending impulse +0x774, slide +0x780, collider entries
+0x790 (stride 0x28: half-height, radius, 32 bytes of placement). Component location: +0x190 (ComponentToWorld
translation), rotation +0x180. FHitResult: flags +0 (bit0 blocking, bit1 start penetrating), Time +8, Normal +0x28,
ImpactNormal +0x34, TraceStart +0x40, TraceEnd +0x4c, PenetrationDepth +0x58, Actor (weak) +0x68, Component (weak)
+0x70.

### 1.2 The custom-collider move [confirmed]

`BP_df_character` BeginPlay: `RegisterCustomColliders([CapsuleComponent as OBCapsuleComponent, PlayerCollision])`
(dis_BP_df_character.txt m049d3). The native stores {half-height, radius, placement} per collider and sets +0x74c.
From then on every `MoveUpdatedComponent` of Dan (UOB vtable +0x470):

1. For each collider: `SetCapsuleSize(root radius, collider half-height, true)`, `SetCapsuleSize(collider radius,
   half-height, true)`, root capsule vtable +0x800 with the collider's placement, then the sweep copy 0x64d470
   (Delta, rotation, flags, OutHit). The result with the shortest distance from the start wins.
2. Restore 96 / 50 (+0x7a0 / +0x7a4) and the default placement (+0x7a8); commit the winner with 0x64ec60.

Consequences: PlayerCollision (25 radius, same centre) sits inside the 50-radius root and is swept with the root's
collision responses, so the root always wins: the second collider changes nothing except cost (summary side finding).
ResolvePenetration's overlap test uses the restored root shape, consistent with the winning sweep. The sweep copy's
hit filter is the engine's: an initial overlap is ignored only when flag 4 is clear and ImpactNormal . MoveDir > 0.

## 2. Penetration resolution in this build [confirmed]

`SafeMoveUpdatedComponent` (0x1edadb0): the move runs with flags 4|8 (the cvar is 0), so any initial overlap blocks it
and returns `bStartPenetrating`. Then `ResolvePenetration(GetPenetrationAdjustment(Hit), Hit, Rot)` and, if that moved
Dan, a retry of the original move.

`UMovementComponent::ResolvePenetrationImpl` (0x1edafc0), branches as in 4.21 (no fifth "original move" branch):

| Branch | Code | Move |
|---|---|---|
| (i) | 0x1edb063-0x1edb0ea, 0x1edb1a9 | OverlapTest at TraceStart + MTD with the shape inflated by 0.1; clear -> teleport by the MTD (no sweep) |
| (ii) | 0x1edb0f0-0x1edb168 | flag 4 cleared; sweep by the MTD with a hit |
| (iii) | 0x1edb1e9-0x1edb2ab | if (ii) started penetrating: second MTD from that hit (UCMC +0x478, clamped), sweep by MTD1 + MTD2 |
| (iv) | **0x1edb2ad-0x1edb380** | MoveDelta = ConstrainDirectionToPlane(Hit.TraceEnd - Hit.TraceStart) (= this frame's attempted Delta); if non-zero, sweep by MTD + MoveDelta |

01.00: same function at 0x1ed8340, (iv) at 0x1ed862d; the 0x2a bytes of (iv)'s set-up are byte-identical:
`488b4c2418 498b4500 4c89ef c5fb10414c c5fb104940 c5f85cc1 c5fa104954 c5f25c4948 ff90d8040000`.

The stuck path [confirmed]: MoveAlongFloor -> SafeMove start-penetrating and not resolved -> SlideAlongSurface ->
still penetrating -> OnCharacterStuckInGeometry -> bJustTeleported -> PhysWalking does not recompute velocity from the
(zero) displacement (the test at 0x65205a). So while stuck Dan's velocity is CalcVelocity's: full input reaches 812 cm/s
in ~0.16 s (5120 cm/s^2) and stays there; each frame's attempted move is 812 x dt.

## 3. Frame-rate-dependent steps, ranked

Numbers per frame at 30 / 60 / 120 / 237 FPS:

| Quantity | 30 | 60 | 120 | 237 | Source |
|---|---|---|---|---|---|
| attempted move while stuck, 812 x dt | 27.1 cm | 13.5 | 6.8 | 3.4 | section 2 |
| (iv) direction off the stick direction for a 1 / 3 / 5 cm MTD at right angles | 2 / 6 / 11 deg | 4 / 13 / 20 | 8 / 24 / 36 | 16 / 41 / 56 | atan(MTD / move) |
| standoff left by PullBackHit after a blocked walking move | 1.0 cm | 1.0 | 0.68 | 0.34 | 0x64da14-0x64da76: back-off = max(0.1, 0.1 x Dist) up to 10 cm, then 1 cm, + 0.1% |
| move from rest (after a frame that set velocity to the displacement), a x dt^2 at 5120 | 5.7 cm | 1.4 | 0.36 | 0.09 | PhysWalking 0x652096 |
| step-up forward probe (the blocked remainder of the move) | <= 27 cm | <= 13.5 | <= 6.8 | <= 3.4 | MoveAlongFloor -> StepUp |
| per-tick involuntary impulse that survives the frame's deceleration (book pedestal, 49 cm/s per tick) | none (85.7 decel) | +6 | +28 | +38 cm/s per tick | study-npc-tick-rate 3b arithmetic |

### R1 (high). Fallback (iv) loses the player's input [confirmed code; effect found]

In a corner made of two separate meshes (door-frame stone and the pipe) the first MTD points out of one surface and
into the other; (ii) fails, (iii) fails when the combined MTD still points into one of them or another surface is within
the back-off distance. (iv) is the escape: "MTD plus the way the player pushes". At 30 FPS its direction is the stick's
(2-11 deg off for MTDs of 1-5 cm), so pushing away from the corner gets Dan out in one frame. At 237 FPS the same
push is 3.4 cm against the same MTD: the direction swings 16-56 deg toward the MTD, i.e. back toward the sweep that
already failed. Pushing away no longer works reliably; Dan stays wedged for as long as each frame repeats the same
failure. With no stick input MoveDelta is zero and (iv) is skipped entirely (both frame rates).

### R2 (medium). Tighter approach, less room for (ii)/(iii) [confirmed arithmetic; link to wedging found]

Fighting against a wall means many short blocked moves. Each leaves Dan 0.34 cm (walking) or 0.1 cm (moves under
1 cm) off the surface at 237 FPS, vs ~1 cm at 30. A sweep shorter than 1 cm whose first hit lies within 0.1 cm is
pulled back to Time 0 and does not move (the copy's "sanity check" sets the new location to the start). In a two-surface
corner the MTD of one surface is a short sweep toward the other, which is now within that distance: (ii) and (iii)
fail more often, leaving (iv), which R1 has weakened. 8x more sweeps per second against the same seams also means 8x
more chances to start a move in a reported initial overlap at a mesh seam.

### R3 (medium). Step-up onto narrow features with 3.4 cm probes [found; the trace decides]

MaxStepHeight 100 > half-height 96; StepUp is tried for any blocking hit whose impact is less than 46 cm above the
capsule centre (142 cm above the feet). At the P19 spot the kerb edge, the arch's base stones and the pipe's
knee-high spout are all step-up candidates. StepUp lifts by up to 100, moves forward by the blocked remainder of this
frame's move and steps down 104.8. At 30 FPS a 27 cm probe overshoots a narrow top or runs into the wall/pipe above it
(rejected, reverted); at 237 the 3.4 cm probe lands Dan on the near edge of the spout or a stone and the down-sweep
accepts it (edge tolerance = inside the 50 cm radius; perching is off: PerchRadiusThreshold 0). Dan then stands half
on a feature between the frame and the pipe, a position from which every move starts in contact with two or three
surfaces.

### R4 (medium-low). Restart from rest after a blocked frame [confirmed code; effect found]

When a move is blocked without the stuck path (slid to a stop against a corner), PhysWalking sets
`Velocity = displacement / dt - slide` = ~0. The next frame accelerates from zero: 0.09 cm at 237 vs 5.7 cm at 30 per
frame (dt^2). Moves under 1 cm are pulled back 0.1 cm when they hit anything, so at 237 the alternation "tiny move,
pulled back, velocity zero" can hold Dan in place in a corner with the stick held, and if a penetration occurs in that
state the (iv) MoveDelta is 0.09 cm.

### R5 (spot-dependent). Per-tick involuntary pushes [confirmed native, Blueprint list from study-npc-tick-rate]

Duration-0 impulses added every tick (`Interactive_Book_Pedestal.RepelDan` while Dan is on a pedestal, the Scarecrow
Fields Grain Grinder, `Slide_Pusher`, the TD wheels) build up above ~52 FPS (pedestal) / ~79 FPS (grinder outer ring)
to MaxSlideSpeed 1828.8 cm/s, 2.25x Dan's walk, and pin him into whatever lies in the push direction. Not visible in
the P19 screenshot (no pedestal in view), so probably not this instance; the trace's impulse rows settle it.

### R6 (low). Wall knock-back while swinging [confirmed: dt-correct]

`BP_PlayerWeaponBase.GenerateHitFX` -> `SetInvoluntaryMotion(-forward x 10, 0, force)`: 10 x 0.9525 x 30 x 16/14 =
326.6 cm/s of slide, once per >= 0.2 s, only with no enemy near. The slide decays at 2571.75 cm/s^2 x dt: ~21 cm at
237 FPS, ~26 cm at 30 (the PS4's coarse steps hold it a whole frame). Not amplified at high FPS; with E1 (one hit
effect per contact, on by default) the repeats that feed it are gone anyway. It does push Dan backwards from the struck
surface, at this spot toward the pipe and post: an input to the wedge geometry, not a frame-rate cause.

### R7 (low). Enemies [confirmed engine behaviour]

The CMC has no pawn-pushes-pawn path; NPC moves are swept against Dan's capsule and stop. NPCs reach Dan only through
impulses: Dan's own knock-back when hit (`ProcessDamageInternal`, one-shot, dt-correct) can throw him into the corner.
The depenetration cap against pawns (100) is irrelevant at these depths.

### Not frame-rate dependent, noted

- `p.InitialOverlapTolerance` does not reach Dan (sweep copy hard-codes 0.0); movers without custom colliders (NPCs included: their UOB move falls through to the engine's MoveComponent when +0x74c is 0) use it.
- The custom colliders: redundant second capsule, six SetCapsuleSize per move (P18 cost, summary).
- OnCharacterStuckInGeometry's counter is disabled (period -1): no free stuck counter to read.

## 4. Fixes

One change per launch; each behind a switch, off until the trace has shown the failing branch.

### Fix B: minimum move for fallback (iv) (native, removes the confirmed frame-rate dependence) — recommended fix

Site (both builds, byte-checked 0x2a-byte block above): the call `ff 90 d8 04 00 00` (`call [rax+0x4d8]`,
ConstrainDirectionToPlane of MoveDelta) at **01.02 0x1edb2d1 / 01.00 0x1ed8651** (XML 0x22db2d1 / 0x22d8651) becomes
`e8 <rel32> 90`, a call into a near trampoline (the physx-query hook's stub pattern) that calls a SysV helper:

```
FVector helper(UMovementComponent *self, FVector d)    /* xmm0 = d.xy, xmm1 = d.z in and out */
  d = self->vtable[0x4d8/8](self, d)                    /* the call it replaces */
  len = |d|; if len == 0 return d                       /* no input: unchanged, as stock */
  m = min(|*(FVector*)(self + 0x104)| / 30, 50)          /* one PS4 frame of the current velocity, capped */
  if m > len: d *= m / len
  return d
```

- Effect: (iv) behaves at any frame rate as at 30 FPS: MTD plus one 30 FPS frame of movement in the attempted
  direction. At 30 FPS it changes nothing (m = len).
- Scope: every movement component's fallback (iv) (Dan, NPCs); (i)-(iii) and normal moves untouched. It runs only after
  three failed resolutions.
- Risks: a 27 cm swept step in one 4 ms frame (a visible pop, but swept: it cannot cross geometry, and the same step
  happened on PS4); the velocity is the last CalcVelocity result, so a stale high velocity (just after a knock-back)
  gives a longer step, capped at 50 cm. Release build needs the hook (not a dev tool): a switch such as
  `GOW3_DEPEN_MIN_MOVE` / a Performance-patches style launcher row, default off until verified.
- Not possible as a pure XML byte patch: no room in place for the length test.

### Fix A: cvars through the override pak (no code)

Route [confirmed]: `GOW3_UE4_CVARS="name=value;..."` -> `[SystemSettings]` of the override pak's PS4Engine.ini
(`scripts/ue4_override.py` `apply`, lines ~577-584). Both are `FAutoConsoleVariableRef`s read on every call
(`cmp [rip]` in SafeMove, `vmovss [rip]` in GetPenetrationAdjustment), so start-up values work; for a permanent
setting, add them to `values` behind a medievil.ini switch.

| Cvar | Effect on Dan [confirmed path] | Risk |
|---|---|---|
| `p.MoveIgnoreFirstBlockingOverlap=1` | SafeMove no longer forces flags 4\|8; Dan's sweep copy then ignores an initial overlap whenever the move points out of that surface (dot > 0). Moves out of a wedge proceed without ResolvePenetration; moves into it are still blocked. Frame-rate independent | all movers (NPCs, projectiles via 0x1ecc820). Flag 8 cleared: blocking-overlap hit events are dispatched for such moves (Blueprint OnHit handlers may fire more). Epic's pre-4.x behaviour, low-medium |
| `p.PenetrationPullbackDistance=0.5` (from 0.125) | every MTD 0.375 cm longer: Dan leaves a penetration with more clearance, fewer re-penetrations next frame; partly offsets R2 | small visible pushes off walls; all movers. Low |
| `p.InitialOverlapTolerance` | **no effect on Dan** (hard-coded 0 in the game's sweep copy) | - |

### Fix C: per-tick involuntary pushes (only if the trace shows impulses at the wedge)

The native impulse path is one-shot and dt-correct; the problem is Blueprint callers adding an impulse every tick.
Plain dt-scaling is wrong: on the PS4 an impulse below the per-frame deceleration acts as a constant tug of its own
size for the whole frame (pedestal: 49 cm/s), dt-scaled at 237 it becomes 4 cm/s. Two options:
- per asset (preferred, as planned for the Grain Grinder, S4 of study-physics-ai-tick.md): same-length Blueprint edits
  in `Interactive_Book_Pedestal.RepelDan`, `BP_GrainGrinder.Update`, `Slide_Pusher.RepelDan`, after reading each
  tick path;
- native, in the UOB TickComponent slot (+0x320, 0x653b10 / 0x651830): when a duration-0 non-forced impulse arrives on
  consecutive ticks, add it as slide x (30 x dt) and hold a non-accumulating push of the impulse's own size for that
  tick (reproduces both PS4 regimes). Medium risk: every per-tick caller in the game changes at once.

### Fix D: unstick safety net (last resort)

In the UOB TickComponent slot, Dan only (release build): if the stick is held (Acceleration +0x264 non-zero) for
0.75 s, Dan's location moved < 1 cm in that time, and the frame showed stuck evidence (a start-penetrating move each
frame, OnCharacterStuckInGeometry, or Falling with |dz| < 0.5 cm for 0.5 s), call the engine's
`AActor::TeleportTo(current location, rotation, bIsATest=false, bNoCheck=false)` (behind `K2_TeleportTo`, exec 0x28430a0
/ 0x28402e0), which runs `UWorld::FindTeleportSpot`'s encroachment search; if that fails, the game's own
`LastSafeLocation` (BP_df_character's pit / water respawn point). Risks: can pop Dan through a thin wall when the search
picks the far side; hides the cause; must not run during scripted movement, cutscenes or the death lift. Build only if
B and A leave wedges.

## 5. Recommendation

1. **S1, the Dan state trace (section 6)**, dev build, off by default. It answers which branch fails at the P19 spot and
   whether R3 (step-up), R5 (impulses) or R2/R4 are involved, so the fix order below follows data, not toggles.
2. **Fix B** if the trace shows the stuck frames ending in a failed (iv) with a short MoveDelta (expected).
3. **Fix A** (`p.MoveIgnoreFirstBlockingOverlap=1`) as its own launch, then `p.PenetrationPullbackDistance=0.5` as
   another.
4. Fix C only with impulse rows at the wedge; fix D only if B + A leave wedges.

## 6. Dan state trace (S1) design

Dev build only (`GOW3_DEV_TOOLS`), `GOW3_DAN_TRACE=1`, pattern of `src/runtime_physx_queries.c` /
`src/physx_query_hook.h`: a build table per game version, every site checked before anything is written, no log
line while the game runs.

### 6.1 Hook points (both builds)

**Vtable slot wraps in the UOB vtable at 0x4ec97e0 (same address in 01.00 and 01.02; data writes only, no code
bytes)**. Check per build: slot value == base + expected function (table in 1.1) and the function's first bytes are
the expected prologue. Each wrapper is a SysV host function that calls the original from the saved slot; for calls on
objects other than Dan's CMC it only compares one pointer and forwards.

| Slot | Function (01.02 / 01.00) | Signature (SysV) | Records |
|---|---|---|---|
| +0x320 | TickComponent 0x653b10 / 0x651830 | (this, float dt xmm0, int TickType, FTickFunction*) | frame row start/end; Dan detection; stuck detector |
| +0x470 | MoveUpdatedComponentImpl 0x653cb0 / 0x6519d0 | bool (this, const FVector* Delta, const FQuat* Rot, bool bSweep, FHitResult* OutHit, int Teleport) | M row: Delta, sweep, teleport, result, location before/after, OutHit summary, nesting (inside resolve / step-up / slide) |
| +0x478 | UCMC GetPenetrationAdjustment 0x1ea1e00 / 0x1e9f180 | FVector (this, const FHitResult*) | P row: MTD, clamped or not, pawn or geometry |
| +0x480 | UCMC ResolvePenetrationImpl 0x1ea1f80 / 0x1e9f300 | bool (this, const FVector* Adj, const FHitResult* Hit, const FQuat*) | R row: Adj, Hit, MoveDelta = TraceEnd - TraceStart, the nested M rows' sequence -> branch (i: non-sweep move; ii: first sweep; iii: sweep after a start-penetrating (ii); iv: last sweep = Adj + MoveDelta), result |
| +0x6c8 | StepUp 0x1eaef20 / 0x1eac2a0 | bool (this, const FVector* GravDir, const FVector* Delta, const FHitResult* InHit, FStepDownResult*) | S row: Delta, InHit, result, dz |
| +0x838 | OnCharacterStuckInGeometry 0x1ea8100 / 0x1ea5480 | void (this, const FHitResult*) | K row |
| +0x490 | SlideAlongSurface 0x1ea1fc0 / 0x1e9f340 | float (this, const FVector*, float, const FVector*, FHitResult*, bool) | count, result (optional detail) |
| +0x7f8 / +0x708 / +0x808 | PhysWalking / PhysFalling / PhysFlying (table 1.1) | void (this, float dt, int Iterations) | mode iterations per frame |

**Native pair wrap** (as the physx-query natives): `SetInvoluntaryMove` (pair slot 0x4ece9d0, exec 0x660ea0 /
0x65ebc0): I row with the impulse, duration, force flag and the calling Blueprint function from the FFrame (who
pushed Dan).

**Optional detail, code patch**: the direct call to the sweep copy in MoveUpdatedComponentImpl (`call 0x64d470` at
01.02 0x653ea3 / 01.00 0x651bc3, an E8 rel32) retargeted to a trampoline: per-collider results. Only if the M rows are
not enough.

**Finding Dan's CMC**: in the TickComponent wrapper, CharacterOwner (+0x188) -> UObject class (+0x10) -> class
FName (+0x18) text == `BP_df_character_C` (`gow3_fname_text`); cache the CMC pointer with the owner's InternalIndex
(+0xc) and re-check when either changes (level loads). Hit actors / components: resolve the weak pointers (+0x68 /
+0x70) with the game's own `TWeakObjectPtr::Get` (01.02 0xb28260 / 01.00 0xb255e0, as GetPenetrationAdjustment calls
it) on the game thread and store the object's FName and its class FName (indices; text at dump time).

### 6.2 Per-frame row (F)

frame (flip counter), time, dt, MovementMode (+0x1a8), location (UpdatedComponent +0x190) before and after the tick,
yaw, Velocity (+0x104) before / after, input Acceleration (+0x264), slide (+0x780), pending impulse (+0x774) + flag
(+0x74e), duration (+0x770), paused (+0x750), CurrentFloor flags / FloorDist / ImpactNormal / floor actor
(+0x318 / +0x31c / +0x328+0x34 / +0x328+0x68), bJustTeleported (+0x3b3 bit 5), and this frame's counts: moves,
start-penetrating moves, resolves by branch and result, step-ups tried / taken, stuck calls, slides, impulses.

### 6.3 Buffers, triggers, output

- Two rings written by the game thread only: frame rows (8192, ~35 s at 237) and event rows (131072, ~13 s at
  ~10k events/s); fixed-size records, ~10 MB. On a trigger the game thread swaps in a second pair of rings (one
  pointer store) and the window thread writes the full one: no game-thread hitch, no lock on the hot path.
- Triggers: a dev hotkey (as the other dev triggers), and the **automatic stuck detector** in the TickComponent
  wrapper: stick held for 0.5 s of game time, net displacement < 2 cm, and at least one of: a start-penetrating move,
  OnCharacterStuckInGeometry, a failed resolve, Falling with |dz| < 1 cm for 0.3 s. At most one dump per 15 s, 10 per
  run; one line in the run log per dump (file name and reason), nothing else while running.
- File: `user/logs/dan-trace/dan-trace-<date-time>-<n>.csv` (under the D: junctions per the large-data rule), header
  `# dan-trace v1 build=<01.00|01.02> reason=<hotkey|auto-stuck> frame=<n>`, then rows `F,...`, `M,...`, `R,...`,
  `P,...`, `S,...`, `K,...`, `I,...` with the frame number as the join key and names as text.
- Analysis: `research/tools/dan_trace.py` (to write with the tool): the last 2 s before the trigger, the first frame
  with a start-penetrating move, the resolve branch histogram, MoveDelta and MTD lengths, step-up outcomes, the actors
  and components touched, the impulse sources.
- Cost when on: one pointer compare per wrapped call for NPC CMCs; Dan's ~10-40 events a frame at a few ns each.
  When off: nothing installed.

## 7. Repro and test plan

Each step is one launch with the user's go; no periodic logging; medievil.ini re-read before each launch.

| # | Build / change | Where / what | Expect / decides |
|---|---|---|---|
| T1 | dev build + `GOW3_DAN_TRACE=1`, 237 cap | Sleeping Village, the door of the screenshot (arched door, drain pipe with a low spout, kerb): walk and attack into the corner between arch and pipe, push away with the stick, 2-3 min; also fight an enemy there | auto or hotkey dumps. Read: which branch the last frames end in, MoveDelta / MTD lengths, step-up onto the spout or kerb, impulse rows |
| T2 | same, cap 60 (then 30 if the limiter allows) | same routine, same time | the same corner should produce fewer or no dumps; compare standoffs (M rows' distance to the surface), (iv) lengths, step-up results |
| T3 | fix B on, 237 | same | stuck frames end in a successful (iv); no wedge in the same time. Watch for visible pops |
| T4 | fix B off, `GOW3_UE4_CVARS=p.MoveIgnoreFirstBlockingOverlap=1`, 237 | same | fewer resolves (moves out of an overlap pass directly); watch NPCs and projectiles for odd hits |
| T5 | `p.PenetrationPullbackDistance=0.5` alone | same | fewer repeated start-penetrating moves |
| T6 | regression pass with the chosen fix | Scarecrow Fields grinder, a book pedestal, pushables, stairs and ledges in SV / Hilltop | no new behaviour beyond the fix's |

Determinism aid if the spot does not reproduce: a manual save next to the door (the user's save rules), and a fixed
camera; the trace's location rows give the exact capsule position to return to.

## 8. Fix B and the Dan trace S1: fix built (2026-11-26)

Cards [ue4/depen-min-move](../patches/ue4/depen-min-move.md) and [tooling/dan-trace](../patches/tooling/dan-trace.md).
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

## 9. The 2026-11-26 dumps, the in-mesh wedge and fix D (fix built 5bafe27)

Ten trace dumps from one session at 237 FPS (`user/logs/dan-trace/20261126-*.csv`, read with `dan_trace.py`; numbers
below are from the last 2 s of each). Cards [ue4/dan-unstick](../patches/ue4/dan-unstick.md) and
[tooling/dan-trace](../patches/tooling/dan-trace.md). **Fix D and the trace changes: fix built `5bafe27`; not run.**

### 9.1 The dumps [found, from the trace]

| Dump | Where | State | What blocks |
|---|---|---|---|
| 1 (auto) | (68326, -8273, 839), SV_Window_C23 + the villager CH_NellieMad's capsule | walking, stick swept 70 deg, 0.5 s still; escaped later | every move blocked at t = 0 into the window's overhang (contact 83.5 cm above the centre, normal (0.64, -0.15, -0.75)) or Nellie; the slides along the window's plane blocked by it (dot 0); 2 (ii) resolves (one with a 10.3 cm MTD from Nellie) set bJustTeleported |
| 2 (F7) | (68342.4, -8460.2, 817.6), on the sidewalk, SV_RainDrain_12 | stage 1 without penetration, minutes | every move (in every stick direction, away from the pipe too: dot +0.74) and the 95 cm step-up up-sweep (dot +0.11) blocked at t = 0, depth 0, normal (0.66, 0.74, 0.11); \|v\| 0; no resolve, no stuck call |
| 3 (auto) | (68318.9, -8442.8, 815.5), SV_Main_Farmhouse_Meshes_5 | stage 1 "can jump but not move" | every move start-penetrates by 0.002 cm (normal (0.83, -0.53, 0.14)); 240 resolves end in (i) "teleport by MTD \|0.13\|", reported resolved, Dan not moved; 116 OnCharacterStuckInGeometry calls in 3 s |
| 4 (F7) | (68297.8, -8444.7, 918.3), 1 m up | stage 2, "fully locked" | 7 wall knock-backs (SetInvoluntaryMotion <- GenerateHitFX <- BP_PlayerWeaponBase_C) in the 8 s before; a jump (rising 5 cm a tick); at tick 171217, vz +748, **walking** with CurrentFloor = the farmhouse 102.4 cm below, normal (0.43, 0.78, 0.45) (63 deg, not walkable), floor flags 0x81; then every tick one PhysWalking and one PhysFalling iteration, every move (and a 1.00 cm side step) blocked at t = 0 by SV_RainDrain_12 (n (0.32, 0.95, 0.07)) |
| 5 (auto), 7 (auto), 6 (F7) | (68299.2, -8444.8, 913.3) | stage 2 again (the user saw 6 as "on the ground": z 913 is ~1 m above the sidewalk) | 5 / 7: 379 / 429 start-penetrating moves, 235 / 280 resolves ending in (ii) "resolved" with a 1.94 cm MTD, Dan not moved; 6: no penetration, every move blocked at t = 0 by the pipe, floor 102.4 cm below |
| 8 (F7) | - | moving 313 cm (after escaping) | - |
| 9 (F7) | (67967.9, -5374.4, 187.8), SV_Main_Building_04_2 + BP_SV_StreetLights | stage 1 on the ground | \|v\| 0 at 43 % of the held ticks: each tick restarts from rest (R4): 0.09-0.11 cm moves, blocked at t = 0 (PullBackHit 0.1 cm); the slide along the wall face (n (-0.93, -0.35, -0.12)) blocked by that face; every step-up rejected at once: the impact is 52 cm above the capsule centre (> 46 = half-height - radius) |
| 10 (F7) | (67872.0, -5181.5, 265.4), SV_RainDrain_3 | stage 1 on the ground | \|v\| 0 at 60 %: 0.12 cm moves blocked at t = 0; the step-up's up-sweeps (5.06 cm, then 92.8 cm) blocked at t = 0 by the pipe (n z 0.03); the pullback for a 5 cm sweep is 0.5 cm |

Per-dump metrics (`dan_trace.py --compare`): swept moves blocked at t = 0: 3: 9 %, 4: 34 %, 6: 100 %, 9: 61 %,
10: 79 %; step-up up-sweeps blocked at t = 0: 9: 283 of 366, 10: 995 of 1,251; resolves that moved Dan: 3: 0 of 246
(i), 4: 5 of 471.

### 9.2 What the game's stuck path does [confirmed in code; the (i) effect found in the dumps]

- `OnCharacterStuckInGeometry` (01.02 0x1ea8100, 01.00 0x1ea5480, UOB vtable +0x838): sets bJustTeleported
  (+0x3b3 bit 5) only; its warning counter is dead (period -1). **It moves nothing.** The trace's old label
  "just-teleported (stuck path)" counted these and every resolve that reported success (UCMC::ResolvePenetrationImpl
  ORs its result into bJustTeleported); it now reads "bJustTeleported set".
- `ResolvePenetrationImpl` branch (i) (01.02 0x1edb063-0x1edb0ea, 01.00 0x1ed83e3-0x1ed846a): `OverlapTest` (movement vtable
  +0x468 = 01.02 0x1eda480 / 01.00 0x1ed7800; FCollisionQueryParams, InitCollisionParams (+0x460), GetWorld,
  `OverlapBlockingTestByChannel` 0x1e6fe70) at Hit.TraceStart + MTD with the capsule inflated by 0.1 cm
  (`GetCollisionShape` +0x708, channel `GetCollisionObjectType` +0x4d0, IgnoreActor = UpdatedComponent +0xe0);
  free -> `MoveUpdatedComponent(MTD, no sweep, TeleportPhysics)` at 0x1edb1a9. For Dan that is UOB
  MoveUpdatedComponentImpl (0x653cb0), the custom-collider path (resize, the sweep copy 0x64d470, keep the shortest,
  commit 0x64ec60). **Dan's non-sweep moves never move him**: 0 of 2,538 non-sweep moves in the ten dumps moved him
  [found]. The copy's non-sweep path (0x64d898 -> 0x64da87 -> 0x64dcb1) returns a valid result; the instruction that
  drops it (in the selection 0x653eac-0x653fb2 or the commit 0x64ec60) is not pinned. Both colliders get the same
  non-sweep delta, so "the shortest result wins" alone does not explain it. Consequence: (i) reports success,
  bJustTeleported is set, the next frame penetrates again (dump 3's loop). Through the trace:
  `game unstick (i) teleport by MTD 246: reported resolved 246, moved Dan in 0`.
- (ii) "resolved" while blocked at t = 0 (dumps 5, 7): MoveUpdatedComponent returns true for a processed sweep, so
  the branch reports success with a zero move.
- UOB `PhysFalling` (01.02 0x652380, stock 4.21 + slide): TwoWallAdjust's SafeMove at 0x6531bf; `if (Hit.Time == 0)`
  (0x6531c8) a 1 cm side step along (OldHitNormal + Hit.ImpactNormal) in 2D (SafeMove 0x6533ae); then
  `if (bDitch || IsValidLandingSpot (+0x890) || Hit.Time == 0) ProcessLanded (+0x730)` at 0x6533b3-0x65341a.
  **Stage 2's switch to walking is this stock rule: the side step blocked at t = 0 lands Dan wherever he is**, without
  IsWalkable / floor distance (they are not bypassed, the rule does not ask them). ProcessLanded -> walking; the
  next PhysWalking finds no walkable floor -> falling -> the same pinch -> landed: one walk and one fall iteration a
  tick, vz zeroed, no gravity build-up, forever.
- `LastSafeLocation` (BP_df_character): only the death recovery (pit / water: `K2_SetActorLocation(LastSafeLocation +
  (0, 0, 300))`, the death lerp `K2_SetActorLocationAndRotation`). The Blueprint has no stuck handling; the user's
  "the game tried to un-stick him" is (i) / (ii) reporting success every frame.

### 9.3 Frame rate (for the 60 FPS run)

Dumps 9 and 10 are R4 and R2 of section 3 seen in the game: from rest each tick moves 5120 x dt^2 (0.09 cm at 237,
1.4 cm at 60) into a 0.1 cm pullback; step-up up-sweeps start 0.1-0.34 cm off the pipe and are pulled back to 0. At
60 FPS the same corner should show longer first moves, 1 cm standoffs and step-up up-sweeps that clear; stage 2's
landing rule does not depend on the frame rate (its trigger, a two-wall pinch with every sweep at t = 0, may). The
`--compare` rows to read: main move size, blocked at t = 0 share, pullback, ticks from rest, step-up probe and
up-sweeps blocked, resolves that moved Dan, ticks walking with no floor, stuck-window ticks.

### 9.4 Fix D (GOW3_DAN_UNSTICK): fix built 5bafe27

- Hooks (release and dev): UOB vtable 0x4ec97e0 slots +0x320 (TickComponent) and +0x470 (MoveUpdatedComponentImpl).
  Checked per build (src/dan_unstick_hook.h): those slots plus +0x468 (OverlapTest) and +0x588 (SetMovementMode:
  01.02 0x1e9bfa0, 01.00 0x1e99320) hold base + the function; the heads of the five functions (MoveComponentImpl
  01.02 0x1ee2000, 01.00 0x1edf380, the +0x470 slot of 54 component vtables); branch (i)'s block (the OverlapTest
  call and its argument set-up, identical in both builds); UOB MoveUpdatedComponentImpl's no-collider path
  (+0x490: `call [r10+0x470]`). With the dev trace on, fix D wraps the trace's wrappers (installed after it).
- Decision (src/dan_unstick_logic.h, shared with the trace): per move, free (moved > 2 % + 0.002 cm), stuck (swept,
  >= 0.01 cm, moved less), neutral; per tick, the window restarts on any free move, 1 cm of drift, or neither state.
  Stage 1: walking (or falling) with the stick held, >= 10 stuck moves, and a start-penetrating move or a move blocked
  at t = 0 with direction . normal >= -0.02 (a plain push into a wall or a corner points into its surfaces and does
  not fire; dump 1's slides along the window and dump 2's up-sweep do). Stage 2: walking with CurrentFloor not
  walkable or > 10 cm below (no stick needed). 0.5 s, then at most once a second.
- Action, on the game thread right after Dan's tick: stage 2 first tries `SetMovementMode(MOVE_Falling)` when the
  capsule is free 2 / 6 / 12 cm below (not again within 3 s at the same spot). Otherwise the search: along the sum of
  the blocking normals 1-60 cm (+2 cm up), the same tilted up 45 deg, straight up 5-60 cm, a ring of 12 directions at
  10 / 20 / 35 / 60 cm (2 / 20 cm up; directions into the surfaces skipped), then LastSafeLocation (its UProperty
  offset read from the class's reflection data). Each candidate: `OverlapTest` with the capsule + 1 cm. The first free
  one: `MoveComponentImpl(delta, no sweep, TeleportPhysics)` on the component, Velocity and the game's slide zeroed,
  stage 2 falling. Offsets stay at 60 cm or less (< the 100 cm capsule diameter): no spot behind a wall Dan is not
  already in. Stuck again within 3 s and 30 cm: candidates closer than twice the last move (8-40 cm) skipped.
- One line per unstick (an event, release too): `Dan unstick (fix D): <why> at (x, y, z): moved to (x, y, z), 2.3 cm
  along the blocking normals (candidate 1, 0 occupied before it), velocity zeroed[, set falling]`, or `... set
  falling (free 2-12 cm below, 3 tests) ...`, or once per spot `... no free spot (... tested, ... occupied); left in
  place ...`. Start-up: `Dan unstick (fix D): on (GOW3_DAN_UNSTICK=1; game build 01.02; ...)` / `off (GOW3_DAN_UNSTICK
  unset; nothing patched)` / `unavailable, nothing patched (...)`.
- Trace (dev): auto-blocked / auto-nofloor dumps (the same decision with 2 cm and no guard), event dumps 1 s (game
  time) after a stuck call, a resolve or an outside move of 1 cm or more (J row), a landing with no walkable floor
  (W row), a fix D unstick (U row); the dump's events are those of its F rows' ticks (dump 2 carried 84,187 events of
  ticks 26391-37505 before its first F row 85745: the event ring outlives the frame ring while Dan stands idle).
- Tests: `dan-unstick-test` (dev and release trees, real images): both images match their own row; every check fails
  on a one-byte change; the decision fires after 120 ticks at 237 FPS / 31 at 60 for the dump 2 / 3 / 4 / 9 patterns,
  not for a slide along a wall, a head-on push, a corner, the stick released, a walkable floor, drifting 1.5 cm, an
  occasional free move; cool-down 1 s; the search on synthetic walls and pipes; the wrappers: unstick 2.3 cm along
  the normals after 0.506 s, the repeat >= 8 cm, stage 2 falling then the move, "no free spot", an NPC untouched, a
  foreign MoveComponentImpl refused. `dan-trace-test`: the old checks plus auto-blocked, auto-nofloor, the four event
  dumps, W / J / U rows, a dump with 8,192 F rows and its older events dropped.

### 9.5 Running it (each one launch with the user's go)

| Test | extra-env.txt | Expect |
|---|---|---|
| T7 (60 FPS lock, dev build) | `GOW3_DAN_TRACE=1` | the same corners; `dan_trace.py --compare <237 dumps> <60 dumps>`; auto-blocked / auto-nofloor / event dumps catch the onset |
| T8 (237, dev build) | `GOW3_DAN_TRACE=1`, `GOW3_DAN_UNSTICK=1` | `Dan unstick (fix D): on (..., in front of the Dan trace)`; at the drain pipe (68342, -8460, 818), the farmhouse corner jump (68298, -8445, 918) and the window by the Nellie Mad villager (68326, -8273, 839): one `Dan unstick` line each time, U rows in the dumps |
| T9 (237, release) | `GOW3_DAN_UNSTICK=1` | the start-up line and the unstick lines; no `Dan trace` line |

## Open questions

1. Which branch fails at the P19 spot (T1). Everything above R1 is a ranking until then.
2. The root capsule's placement call (OBCapsuleComponent vtable +0x800) and the 32-byte placement from collider
   vtable +0x4a8 were not decoded; if PlayerCollision had an offset the second collider could matter. The trace's
   optional per-collider rows answer it.
3. `UWorld::FindTeleportSpot` behaviour in this build (not read; fix D uses its own search with OverlapTest, 9.4).
5. The instruction in UOB MoveUpdatedComponentImpl / the commit 0x64ec60 that drops Dan's non-sweep moves (9.2).
4. Whether `Interactive_Book_Pedestal.RepelDan` really runs every tick on a pedestal (study-npc-tick-rate.md list,
   not re-read here), and where the SV pedestals are relative to the P19 door.

## 10. Runs T7 / T8 (2026-11-27)

- **T7, 60 FPS lock, trace only (dumps 20261127-0420xx..0422xx):** the user could not get Dan stuck at the drain pipe /
  farmhouse corner: "he just slides off; at 247 FPS he can 'stand' in the air at that spot". `dan_trace.py --compare`
  (237 stuck dumps vs 60): start-penetrating moves 488-904 vs 0-6, stuck calls 116-211 vs 0, walking with no floor
  620 vs 0, step-up forward probe median 0.10-0.24 vs 1.3-1.4 cm, step-up up-sweeps blocked at t = 0 up to 995 of
  1,251 vs 14-53 of 634-3,515. Frame-rate dependence: confirmed.
- **T8, 237 FPS, fix D + trace (run 2026-11-27 05:00):** the user: "the fix worked, Dan no longer gets stuck, I tried
  for quite a while at 240 FPS". 23 unstick lines, almost all 2.3-2.4 cm along the blocking normals (one 8.5 cm, one
  25.2 cm). Gap: twice at (68192.5, -8387.4, 989.4), stage 2 about 1 m up, "no free spot (86 candidates within 60 cm
  and LastSafeLocation tested, 86 occupied); left in place" — the stage-2 search should look downward to the floor.
  Correction (the user, 2026-11-27): he never felt stuck in that run; after both moments Dan moved on by himself (the
  next fix D lines are elsewhere; the second had 2 of 460 moves pointing out of their surface: pushing into the wall,
  turning the stick freed him). A small downward search is still worth having; stage 2 may also skip states where the
  stick pushes into the blocking surface.
- **The user, 2026-11-27:** movement generally feels fine; interpolated fixed-step movement is too heavy-handed; clamp
  the step-up probe, the pull-back and the first move from rest to a minimum. Even at 60 FPS Dan gets hung up on
  raised tiles / bumped-out geometry when starting from a stop; at 30 FPS he steps over while holding the stick; at
  240 FPS he can get hung up at full speed (screenshot: raised broken paving slabs by the SV quay,
  research-data/dan-stuck-research-20261126/snag-raised-slabs-20261127.png). So the minimums target 30 FPS sizes.

## 11. Fix (b): Dan's 30 FPS minimum steps (GOW3_DAN_MIN_STEP), fix built

Card [ue4/dan-min-step](../patches/ue4/dan-min-step.md). **Fix built `16b1d36` (2026-11-27); not run.** The user's request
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

## 13. T10b + T10d run (2026-11-27 20:18, fix (b) `=1` with the retry b1 `a5025ac`, fix D off)

The user: "significantly better, Dan moves normally over obstacles, and quickly recovers on anything that would have
previously hung him up at 240" (237 FPS, then a 60 FPS lock in the same launch; stairs without judder). Dumps
20261127-2019..2022 (all ~217-222 FPS): b1 retries 11 (9 taken, 2.18 -> 15 cm), 332 (7 taken, 0.23 -> 8 cm) and two
dumps with 106 / 139 retries none taken (pushing into walls: stock result kept); b2 stand-offs ~0.2-0.35 -> 1.0 cm;
b3 from rest 0.09 -> ~4.8 cm. Status: run (the user). Next: T10e (fix (b) + fix D at the drain-pipe corner), then
defaults.

## 14. T10e and defaults (2026-11-27)

T10e (fix (b) `=1` + fix D, trace, 237 FPS, the drain-pipe / farmhouse corner, jumps and wall swings): the user,
"over numerous attempts, Dan never got stuck; he might hang in the air for a moment, then drops to the ground"; 28 fix
D unsticks, all "moved to" a verified free spot, no "no free spot". Both are launcher Performance patches, on by
default: "Unstick Dan from geometry" (`perf_dan_unstick`) and "Movement steps like 30 FPS" (`perf_dan_min_step`).
Fix B (`GOW3_DEPEN_MIN_MOVE`) stays off: no run ever reached fallback (iv).
