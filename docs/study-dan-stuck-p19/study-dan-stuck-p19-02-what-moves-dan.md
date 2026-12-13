Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 02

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
