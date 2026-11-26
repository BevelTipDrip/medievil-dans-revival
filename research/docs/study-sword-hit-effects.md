# Study: why one sword swing at a wall makes dozens of hit effects, and a de-duplication patch

Status: **found** (static analysis of the cooked Blueprints of both game builds, plus the counting run of
2026-11-26 02:02, `user/logs/physx-queries/physx-queries-20261126-020246.csv`). No launch, no build, no game-code
edit. Parent: P18 in [plan-work-queue.md](plan-work-queue.md); before: [study-sv-hit-effects.md](study-sv-hit-effects.md)
(candidate 1). Research data: `research-data/sword-hits-20261126/` (disassemblies of both builds, class-default dumps,
scripts). Status words: **confirmed** = read directly in the bytecode / class defaults or counted in the CSV;
**found** = inferred from those; nothing here is verified in game.

## Summary

- **The duplicates are mostly a frame-rate-dependent repeat in the base weapon Blueprint (confirmed in the
  bytecode).** `BP_WeaponBase.UpdateHitFXDetectionForPrimitiveList` runs every tick. Each contact (a begin-overlap of
  a weapon collision capsule with a wall / floor / prop component) becomes a list entry that lives 50 ms
  (`DefaultPrimitiveForHitFXDuration` = 0.05). Every tick it tries to find the exact contact point by a sweep from the
  capsule's last pose to its current pose; that sweep is skipped when the last pose already overlapped (the blade is
  inside the wall). **When no exact contact is found, the "approximated" hit effect fires again on every tick until
  the 50 ms run out** (the branch tests `RemoveIt AND IsValid`; it should only fire on expiry). So a contact with
  the blade already inside the geometry gives 2 effects at the PS4's 30 FPS, 3-4 at 60, ~10 at 184 and ~12-13 at 237.
- **The counting run shows exactly that pattern (confirmed in the CSV).** Hit emitters come in runs of consecutive
  frames: at 184 FPS 37% of the swinging frames spawn one, in runs clustered at 16-19 frames (87-103 ms; mean run
  6.8 frames where independent frames would give 1.6); at 60 FPS runs cluster at 6-7 frames (100-117 ms). Per attack
  (counted by Dan's per-attack anim sound, found): **32 hit effects at 184 FPS, 16 at 60 FPS** (same attack rate,
  3.5-3.8 attacks a second). So the count is not frame-rate independent; it doubles from 60 to 184 FPS.
- **The rest are real begin-overlaps (found):** the broadsword's world-collision capsule is 1.8 m by 0.3 m and
  overlaps everything (WorldStatic, WorldDynamic, Pawn, PhysicsBody, Destructible), Dan's arm has a second capsule
  registered as well, collision switches on at the start of each attack (begin-overlaps for everything the blade
  already touches), and the "already hit" list keeps only actors (for the material sound) and only per attack.
  Estimate from the two frame rates: ~10 contacts per attack, ~2.5 of them with the blade already inside.
- **Each effect is expensive:** a particle system (P_Impact_<surface>), a new spawned AkComponent with a line trace
  and an impact sound (`Audio_Play_NonFlesh_Impacts`, on every call), the material-aware impact sound on the first
  hit of each actor per attack, the struck prop's own hit effect / sound (if it implements the damageable
  interface), and controller vibration (the `*WithMotion` sound posts). No decals, no camera shake, no hit-stop.
- **Gameplay is separate:** damage is dealt at the damage capsule's begin-overlap (one per actor per attack), never
  in the effect loop; destructible components skip this loop; the wall knock-back runs once per attack per actor with
  its own 0.2 s cooldown.
- **Recommended patch, E1:** a same-length Blueprint bytecode edit (4 byte strings, one per build, verified by
  re-disassembly) that makes the approximated branch remove its entry after its one effect. One spark / sound per
  contact at any frame rate (the PS4 gave 2 for an inside contact), nothing else changes. Expected (estimate, to be
  run): ~10 effects per attack at any frame rate, i.e. ~70% fewer at 184-237 FPS and ~40% fewer at 60.

## 1. The hit pipeline (confirmed, both builds)

Class chain: `BP_Weapon_BroadSword_C` -> `BP_PlayerSwordBase_C` -> `BP_PlayerWeaponBase_C` -> `BP_WeaponBase_C` ->
`Actor` (the package imports only engine classes as native parents: no OVERBITE weapon class in the eboot; the
whole hit logic is Blueprint; the natives are UE4's overlap / component sweep / GameplayStatics / AkGameplayStatics
and the game's `VibrateWWiseHook` *WithMotion posts). All functions below are byte-for-byte the same logic in 01.00
and 01.02 (only name / import indices differ); the only difference in these classes is `DamageActor` (01.02 adds a
telemetry call) and the broadsword's ubergraph (enchanted-sword health), neither in the effect path.

### 1.1 Detection: begin-overlap of collision capsules, not a trail of sockets

- `BP_PlayerSwordBase.PostBindInit` registers one damage primitive (`DamageCollision`) and one world primitive
  (`WorldCollision`); `BP_PlayerWeaponBase.PostBindInit` adds Dan's `WeaponArmDamageCollision` /
  `WeaponArmWorldCollision` when `UseDanArmCollision` (true for the broadsword). Registration binds the capsule's
  `OnComponentBeginOverlap` (ubergraph of `BP_WeaponBase`).
- Shapes (class defaults, component units): sword `WorldCollision` capsule half height 90, radius 15 (1.8 m x 0.3 m
  along the blade), profile `WeaponWorldCollision`, **overlap** with WorldStatic, WorldDynamic, Pawn, PhysicsBody,
  Vehicle, Destructible (nothing blocks: the blade passes through walls); `DamageCollision` same size, overlaps only
  `EnemyReceiveDamage`. Dan's `WeaponArmWorldCollision`: half height 25, radius 15, on socket `WeaponArmDamageSocket`.
- Windows: custom anim events 8 / 9 (`ProcessCustomAnimEventInternal` -> `SetCollisionEnabled(true / false)`).
  Notify times in the broadsword attack animations (found; read from the notify link values): attack_1 0.10-0.40 s,
  attack_1b 0.00-0.30, attack_2 0.00-0.267, attack_3 (thrust) 0.00-0.50. The next attack can start at the
  "interruptable" notify (0.433 / 0.30 / 0.20 / 0.933 s), so while mashing the collision is on most of the time and
  switches on at the very start of each combo attack.
- "Already hit" state, reset per attack (`ResetCollisionLists` from `IncrementCombo`, `ResetCombo`, the attack-1
  retrigger and attack 2): `DamagedActorList` (actors damaged) and `HitWorldActorList` (actors hit by the world
  capsules). Per contact there is also a short-lived entry list per primitive kind (`HitDamagePrimitiveList`,
  `HitWorldCollisionPrimitiveList`, struct `CollisionPrimitiveForHitFXData`).

### 1.2 Begin-overlap handlers

- `ProcessWorldCollisionPrimitiveBeginOverlap(weapon capsule, OtherActor, OtherPrimitive)`: skip self / owner (Dan);
  skip `DestructibleComponent`s entirely; look for an entry with the same `OtherPrimitive` (component, not actor, not
  weapon capsule). New: `FirstHit = not HitWorldActorList.Contains(OtherActor)`, entry {Duration 0.05,
  InitialImpactPrimitiveLocation = the weapon capsule's centre now, InitialImpactDirectionOfMotion, FirstHit,
  DidDealDamage false}, add the actor to `HitWorldActorList`. Existing: the entry's Duration is reset to 0.05 (and
  its location / direction refreshed): a repeated begin-overlap on the same component extends the entry.
- `ProcessDamagePrimitiveBeginOverlap`: for damageable actors only; `FirstHit = not HasDamagedActor`;
  `DefaultProcessDamagePrimitiveOverlap` -> `DamageActor` -> `ProcessDamage` (**damage happens here, once per actor
  per attack**); destructible components get `FallbackInvokeHitFXHandlers` at once; others get an entry as above.

### 1.3 The per-tick effect loop (the bug)

Weapon tick (`ExecuteUbergraph_BP_WeaponBase`): `RecordWeaponMotionTrackingPosition`, then `UpdateHitFXDetection`
= `UpdateHitFXDetectionForPrimitiveList` for the damage list and for the world list. For each entry (reverse loop):

1. `RemoveIt = (Duration - dt < 0)`; `Duration -= dt`.
2. For each weapon capsule: `GenerateHitResultForPrimitive(capsule, now, last pose, OtherPrimitive)`. Capsule case:
   if the capsule's lower end (at the grip) does not overlap the other component, sweep a sphere along the capsule
   axis and return that hit. Otherwise try three sweeps from the last pose (centre, top, bottom), each only if that
   point of the **last** pose did not overlap. On a hit: `IsValid = true`, `InvokeHitFXHandlers(...,
   Approximated = false)` at the exact contact point, `RemoveIt = true`, stop.
3. After the capsule loop (m0x644): `if not (RemoveIt AND IsValid)` -> **approximated** `InvokeHitFXHandlers(...,
   location = InitialImpactPrimitiveLocation, Approximated = true, FirstHit = entry.FirstHit)`, then the debug draw
   (only with the debug menu's "Debug Weapon Impacts" box). Then the entry is removed if `RemoveIt`.
4. Last poses are stored for the next tick.

So an entry without an exact contact fires the approximated effect on **every** tick while `RemoveIt` is false and
once more on the tick it expires: ticks = floor(0.05 / dt) + 1 (30 FPS: 2, 60: 3-4, 184: 10, 237: 12-13). Every
repeat carries the same `FirstHit`, so the "first hit" sound repeats too. `IsValid` is a function-wide flag, not
per entry (an exact hit of one entry suppresses the expiry effect of a later one in the same tick; minor).

When does the exact sweep fail? When the relevant points of the last pose already overlapped: the blade was inside
the wall / floor / prop a tick ago. That is the case for every begin-overlap raised when collision switches on with
the blade already in the geometry (start of each combo attack, Dan standing at or walking into the wall), for a
second capsule (Dan's arm) entering the same component, and for the blade clipping deep into thin props.

### 1.4 What one effect call does (`InvokeHitFXHandlers`)

1. If the struck actor implements `BP_DamageableEntityInterface`: its `GenerateDamageHitFX` (and its controller's,
   for `BP_EntBase` NPCs): the prop's / NPC's own hit sound / effect ("props are sound sources when struck").
2. If the struck component's object type is 15 or 17, no damage was dealt and `FirstHit`: `OnHitDamageMitigated`
   (player weapons: `VFx_CmbtHit_Invulnerable` emitter). Not for world geometry.
3. `GenerateHitFX` (virtual):
   - `BP_Weapon_BroadSword.GenerateHitFX`: impact event `WPN_Broad_Sword_Dan_Hit` (enchanted:
     `WPN_Enchanted_Sword_Dan_Hit`), `Audio_Play_WeaponImpact` **on every call**: the struck component's owner has a
     CharacterMovementComponent -> `PostMaterialAwareEvent(..., Flesh)` on the weapon's AkComponent; otherwise
     `Audio_Play_NonFlesh_Impacts`: `LineTraceSingle` 100 units forward from the weapon, **`SpawnAkComponentAtLocation`
     (a new auto-destroying AkComponent per hit)**, `SetMaterialSwitch`, `PostAkEventWithMotion`. Then the parent:
   - `BP_PlayerWeaponBase.GenerateHitFX` -> `BP_WeaponBase.GenerateHitFX`: surface type from the component; **if
     `FirstHit`**: `PostMaterialAwareEvent(WwiseImpactEvent, surface)` on the weapon's AkComponent (switches +
     `PostAkEventWithMotion`); **always**: `SpawnEmitterAtLocation(DefaultImpactParticleSystems[visual surface],
     location, rotation from the normal, auto-destroy)`. Map (class default, both builds): SurfaceType1-11 ->
     P_Impact_Armour, Brick, Cloth, Concrete, Dirt, Glass, Metal, Sand, Stone, Wood, Grass.
   - Back in `BP_PlayerWeaponBase.GenerateHitFX`: struck owner is a `BP_EntBase` and `FirstHit` ->
     `SpawnCombatHitFX` (broadsword: `VFX_Slash_TestBroad` / `VFX_Slash_EnchantedSword`). Otherwise the **wall
     knock-back**: `FirstHit`, no `NoKnockback` tag, more than 0.2 s since the last one, no enemies nearby, Dan within
     6 capsule radii of the impact, impact normal within angle limits -> `Dan.SetInvoluntaryMotion(-forward x 10)`.
- No decal (the run's only `decal_spawn` is `BP_DropShadowComponent`), no camera shake (only Dan's shoulder-charge
  bash plays one), no hit-stop (Dan's `SetGlobalTimeDilation` calls are the debug time-dilation keys). The
  `*WithMotion` posts drive controller vibration from the Wwise event.

## 2. The counting run (confirmed in the CSV; attack counter found)

Keys of the run (whole run totals): `BP_Weapon_BroadSword_C::Audio_Play_NonFlesh_Impacts` 7,370 sound posts;
`BP_WeaponBase_C::GenerateHitFX` 7,195 emitters (fewer: surfaces without a map entry); `BPFL_AudioMaterials_C::
PostMaterialAwareEvent` 5,759 (only while swinging); `SpawnCombatHitFX` 58 and the invulnerable emitter 21 (the
NPC at 185-201 s). `BP_df_anim_C::ExecuteUbergraph` sound posts occur only in seconds with hits (342 in 103 s, none
in 418 s without): used here as the attack counter (Dan's attack-swing notifies; found, not checked further).

| Steady swinging | FPS | hit sounds (NonFlesh) / s | material sounds / s | attacks / s | effects per attack |
|---|---|---|---|---|---|
| 213-247 s (237 cap) | 184 | 112.5 | 85.5 | 3.48 | **32.3** |
| 408-431 s (60 lock) | 60 | 60.2 | 52.5 | 3.79 | **15.9** |
| 461-469 s (60 lock) | 60 | 54.4 | 47.0 | 3.89 | 14.0 |

Runs of consecutive game-thread frames with at least one particle spawn (frame rows cover every frame;
`scripts/runs.py`):

| | frames with a spawn | spawns per such frame | mean run (independent frames would give) | run lengths that dominate |
|---|---|---|---|---|
| 184 FPS | 37% | 1.58 | 6.76 (1.60) | 16-19 frames = 87-103 ms (57 of 347 runs), also 1-2 |
| 60 FPS | 56% | 1.81 | 5.24 (2.27) | 6-7 frames = 100-117 ms (54 of 147 runs), also 1-2 |

Reading (found): the long runs are time-based (the same ~0.1 s at both frame rates), i.e. the entry timer, about
twice its 50 ms (open question below); the short runs are the single exact hits. Fitting "per attack = exact
contacts + inside contacts x ticks per 50 ms" to the two frame rates gives ~7 exact and ~2.5 inside contacts per
attack (assumes the same contacts per attack at both rates; an estimate). The material-sound share (0.76 at 184,
0.87 at 60) says almost every contact is with a different actor (modular walls, floor pieces, props), so "one per
actor per attack" alone would remove little; the frame-rate repeat is the big factor.

## 3. De-duplication designs, ranked

Common rule: leave damage (`ProcessDamagePrimitiveBeginOverlap`, `DamageActor`), the lists' gameplay use and the
knock-back untouched; change only how often one contact produces its effect. The port already ships same-length
Blueprint edits per build through the override pak (`scripts/ue4_override.py` `apply_edits` / `edited_asset`: a byte
string that must match exactly once, one variant per build, only the `.uexp` in the pak; examples: unlimited ammo,
debug HUD, voice language). Both builds are covered exactly because each variant is checked against the installed
game's own file.

### E1 (recommended): the approximated branch removes its entry (bytecode, same length)

`OVERBITE/Content/Blueprints/Weapons/BP_WeaponBase.uexp`, function `UpdateHitFXDetectionForPrimitiveList`, statement
m0x7f5 (disk d0x4c9, 30 bytes on disk / 46 in memory): `GetDebugWeaponImpact(self, ShouldShowDebug)`, the first
statement of the approximated branch's debug part. Replace it with 4 x `RemoveIt = true` (EX_LetBool, 7 / 11 bytes,
copied from the function's own m0xc05) + 2 x EX_Nothing: 30 / 46 bytes, same object-reference count.

| Build | old (count in .uexp = 1) | new |
|---|---|---|
| 01.02 (`E:\MediEvil\CUSA11227-0102`) | `19205dffffff18000000000000001ba20100000000000017000b01000016` | `14001201000027` x 4 + `0b0b` |
| 01.00 (`Game Files\CUSA11227`) | `192062ffffff18000000000000001b980100000000000017000a01000016` | `14001101000027` x 4 + `0b0b` |

Checked (scripts/e1_verify.py, in memory only): both builds decode to the four assignments and two nops; decoded
memory size 0xd93 = the header's; all 34 later statements keep their memory and disk offsets (every jump target
intact); file length unchanged. `ShouldShowDebug` is then never written, so it stays false (function locals start
zeroed) and the next `pop_flow_if_not` goes straight to the removal (`if RemoveIt: Array_Remove(Idx)`).

Behaviour: a contact with an exact hit is unchanged (one effect at the contact point, entry removed); a contact
without one gives **one** approximated effect on its first tick and is removed. A later begin-overlap on the same
component (Dan's arm, re-entry) makes a new entry (one more effect) instead of extending the old one. Applies to every
`BP_WeaponBase` subclass (all player melee weapons and projectiles; the enemy projectile bases reference the same
functions), which all had the same frame-rate repeat.

Risks: encoding (verified as above; a wrong byte would break the whole weapon class: test the start of a level and
one swing first); an exact contact that a later tick of the 50 ms would have found now shows at the approximated
location (after a failed first tick the last pose overlaps, so a later tick mostly succeeds only through the
capsule-axis sweep, i.e. when the grip end is outside: rare);
the "Debug Weapon Impacts" drawing of approximated hits is gone (debug menu only); feel: one spark / sound per inside
contact instead of 2 on the PS4 (closest to the PS4 of any option, and the same at every frame rate).

Implementation (not done; propose before coding): an edit list `HIT_FX_EDITS` in `ue4_override.py` like
`INFINITE_AMMO_EDITS`, a medievil.ini switch (default on after the run), a card in `research/patches/ue4/`, a test
that both real files match one variant and re-decode with unchanged offsets.

### E0 (alternative): `DefaultPrimitiveForHitFXDuration` 0.05 -> 0.0 (class default, 4 bytes)

Same file, class default object; tag + value, once per file: 01.02
`69010000000000009301000000000000040000000000000000cdcc4c3d`, 01.00
`5f010000000000008901000000000000040000000000000000cdcc4c3d` (last 4 bytes -> `00000000`). Every entry expires on
its first tick: one effect per contact, like E1. Simpler (no bytecode), but: an entry without an exact hit processed
after another entry's exact hit in the same tick is removed silently (the function-wide `IsValid`), so a contact can
lose its only effect; and it changes the timer of every subclass that inherits the default (the crossbow bolt sets
its own). Second choice.

### E3 (after E1's run, a feel decision): merge contacts within an attack

If E1 still leaves bursts the user does not want: (a) gate the broadsword's per-call impact sound and the base
emitter on `FirstHit` as the designers did for the material sound (one effect per actor per attack: per the run,
most contacts are different actors, so small gain); (b) a time / distance merge per weapon (at most one world effect
per ~100 ms or within ~50 cm of the last): new logic, written into the function's dead debug code (490 + 354 memory
bytes) with same-length jumps: medium risk, needs its own design and test.

### N (not recommended): a runtime gate on the natives

Wrapping `SpawnEmitterAtLocation` / `PostAkEventWithMotion` by their slots (as the physx-queries stats do) keyed on
the calling Blueprint function + location + time is exact for both builds, but treats symptoms: the non-flesh path
spawns an AkComponent before posting (an auto-destroying component never posted to stays alive with its per-frame
work), `PostMaterialAwareEvent` is keyed by the library function (the weapon is two Blueprint frames up), the props'
own `GenerateDamageHitFX` and the per-tick sweeps stay, and the location needs the native's arguments.

## 4. What a run must show (one launch, the user's go)

Dev build, `GOW3_PHYSX_QUERY_STATS=1`, E1 on, the same route (Trolls Head wall: swing at the 237 cap, then at a 60
lock), compared with 020246.csv by `scripts/hits_per_sec.py` (key ids differ per CSV: look them up in the `key`
rows) and `scripts/runs.py`:
- effects per attack about the same at 60 and 237 (prediction ~10; now 16 / 32); the 16-19-frame runs gone;
- material sounds per attack about the effects per attack (first hits);
- the user: one spark and one sound per contact, the wall knock-back still there, props still react, nothing breaks;
- cost: the swinging slowest 1% / 0.1% frames (7.8 / 9.0 ms before) and the RenderThread / task-worker / Wwise CPU
  per second against the static stretch.

A counter that tells exact from approximated effects in the stock game is possible but not needed for the A/B: the
approximated repeats spawn at the identical location (the capsule centre at the begin-overlap), so a hook on
`UGameplayStatics::SpawnEmitterAtLocation` (per-build address) could count identical locations.

## 5. Open questions

- Why the long runs last ~100 ms (two entry lifetimes): a second begin-overlap on the same component resetting the
  timer (Dan's arm capsule, or another body / instance of an instanced component) or two staggered entries. E1 ends
  both (each would give one effect).
- How many contacts per attack come from Dan's arm capsule versus the 1.8 m blade capsule (the arm capsule exists for
  every weapon with `UseDanArmCollision`).
- Whether the "Debug Weapon Impacts" box in the debug menu draws in this build (shows every effect for 1 s).
- The user's combat observation (hit count does not change with FPS) versus this run's 2x from 60 to 184 FPS at the
  wall; in combat the damage-list entries repeat the same way, but enemy hits are fewer and mostly exact.

## E1 run (2026-11-26 10:41, dev build, `GOW3_HIT_FX_ONCE=1` with the reverb gate and the query stats)

Commit `6b8fef0` (switch in `extra-env.txt`, off by default). CSV `user/logs/physx-queries/physx-queries-20261126-104115.csv`,
compared with the 09:51 run (same setup without E1). Trolls Head wall, swinging at 237 FPS (E1: 41-99 s; before:
230-290 s): average 199 -> 220 FPS; median frame 4.87 -> 4.51 ms; slowest 1% 8.30 -> 5.61 ms; slowest 0.1% 9.81 ->
7.14 ms; sound posts 1.0 -> 0.2 and hit emitters 0.5 -> 0.1 per frame; CPU (ms per second) all threads 7,967 ->
5,408, RenderThread 737 -> 341, stage B (DrawRec) 936 -> 620, game thread 884 -> 647. The user: "the massive spikes
no longer happen on wall hits, CPU usage stays fairly low". Run: the level loads and the weapon works with the edit.
One run each; a release A/B and the user's feel check over more play decide the default.

## E1 release A/B (2026-11-26, release build, reverb gate on in both, flip traces)

A = `flip-trace-20261126-100533.csv` (10:05, no E1), swinging 49-90 s; B = `flip-trace-20261126-104721.csv` (10:47,
`GOW3_HIT_FX_ONCE=1`), swinging 30-51 + 53-56 s. Swinging: average 190.9 -> 221.8 FPS, 1% low 130.3 -> 205.4,
0.1% low 117.3 -> 200.2, p99.9 8.10 -> 4.96 ms, frames over 5 ms 6,697 -> 8 a minute, over 6 ms 1,586 -> 0. Calm
(B 16-29 + 67-110 s): 1% low 201.4 (A 160.8), p99 4.65 ms. The user: "it no longer causes the spikes, the frametime
graph stays relatively flat". Open: B's 59-63 s (frames to 21 ms, then 95 / 728 ms frames at 63-64 s) right after
the swinging: asked the user (menu / pause / event?). Status: run (release A/B, one run each).

**Damage check (the user, 2026-11-26):** with E1 off the same number of swings kills the same enemies as with E1 on:
damage unchanged (as the code says: `ProcessDamage` once per actor per attack, outside the effect loop). E1 makes
combat look "a bit less dramatic" (fewer stacked effects). E1 back on in `extra-env.txt`. Note for later: the PS4 at
30 FPS gave about 2 effects per contact without an exact point; a version limited to 30 effects a second per
contact (not once) would match the PS4's look at any frame rate.
