Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 05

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
