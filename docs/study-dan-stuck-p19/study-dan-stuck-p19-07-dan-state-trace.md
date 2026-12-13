Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 07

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
