Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 10

## 9. The 2026-11-26 dumps, the in-mesh wedge and fix D (fix built 5bafe27)

Ten trace dumps from one session at 237 FPS (`user/logs/dan-trace/20261126-*.csv`, read with `dan_trace.py`; numbers
below are from the last 2 s of each). Cards [ue4/dan-unstick](../../patches/ue4/dan-unstick.md) and
[tooling/dan-trace](../../patches/tooling/dan-trace.md). **Fix D and the trace changes: fix built `5bafe27`; not run.**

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
