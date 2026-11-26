# Study: what the Wwise integration does every frame, and how to run it at a fixed rate (2026-11-26)

Static analysis only: nothing was launched, built or edited in the source. Status words: **found** (read in the
eboot / the cooked assets / the CSV) and **confirmed** (direct evidence from two independent sources, e.g. the
disassembly matching the public integration source line for line and the CSV counts). Nothing is fixed, run or
verified. Parent: P18 in [plan-work-queue.md](plan-work-queue.md), candidate 2 of
[study-sv-hit-effects.md](study-sv-hit-effects.md). Related: [study-wwise-stereo-mix.md](study-wwise-stereo-mix.md),
[study-deck-other-threads.md](study-deck-other-threads.md) §1 (the `AK::EventManager` loop and its wake rate).

Inputs: the 01.02 eboot (`out/eboot.elf`, image offset = vaddr) through the 01.02 research tools
(`research-data/sv-hunt-20261125/analysis/`: `edis.py`, `classmap.py`, `xrefs.py`, `eimg102.py`); the 01.00 image
(`fname-research-20261122/image_0100.bin`); the 01.02 paks (`E:\MediEvil\CUSA11227-0102`, `dump_asset.py`,
`kismet.py`, `name_grep.py`); the PhysX query CSV `user/logs/physx-queries/physx-queries-20261126-020246.csv`
(SV Trolls Head: 237 FPS swinging 186-248 s, static 249-303 s; 60 FPS swinging 408-441 s, static 471-513 s); the
public Wwise **2018.1.6** UE 4.21 integration source (the game ships 2018.1.5.6835: `DefaultGame.ini`
`WwiseWindowsInstallationPath=...Wwise 2018.1.5.6835`). Scratch scripts: session scratchpad `wwise\` (`props.py`
UHT property offsets, `counts2.py` per-frame chain counts, `cpu.py`, `masked.py` 01.00 search, `ripscan.py`,
`offs.py`), source copy in `src20181\`.

## Summary

1. **The hypothesis is half right.** The ~950 PhysX queries a frame are the reverb-volume lookup
   (`UpdateAkLateReverbComponentList` -> `FindLateReverbComponentsAtLocation` -> `AVolume::EncompassesPoint`, one
   PhysX read per reverb volume), and they come with an `AK::SpatialAudio::SetPosition` each time. But they do not
   come from `TickComponent`: they come from **`OnUpdateTransform`**, i.e. every time an AkComponent's world
   transform is updated. Animated characters move their socket-attached emitters every frame (Dan alone has eight).
   **Confirmed** (disassembly = 2018.1.6 source; CSV call chains).
2. **Counts (confirmed): M = 10 reverb volumes x N ≈ 93 transform updates per frame (static) / ~120-130 (swinging),
   the same at 237 and 60 FPS.** 99.4% of the static 237 frames and 100% of the 60 FPS frames have a reverb query
   count that is a multiple of 10; the SV audio sublevel has exactly 10 `AkReverbVolume`s with an enabled late
   reverb (its 57 `AkSpatialAudioVolume`s have `bEnable = False` for both late reverb and room).
3. **Occlusion is already on a timer** (`OcclusionRefreshInterval`, default 0.2 s, 0 on Dan's emitters): 2.7 traces
   a frame at 237, 8.4 at 60, ~640 / ~500 a second. Not the problem. Reverb sends (`SetGameObjectAuxSendValues`) and
   occlusion values reach Wwise only when they change (fades).
4. **`AK::SoundEngine::RenderAudio` runs once per game frame** (`FAkAudioDevice::Update`, an `FTicker` core-ticker
   delegate). `AK::EventManager` CPU fits 53 ms/s + 0.89 ms per game frame (106 ms/s at 60, 263 at 237). Whether
   that 0.89 ms is per wake (RenderAudio) or per message (~93 `SetPosition`s a frame) is **not** separable from the
   data: both scale with the frame rate.
5. **Most of the reverb work is probably wasted.** The list it builds is read only by `ApplyAkReverbVolumeList`,
   which runs in `TickComponent`; `BP_AkComponent` (the game's emitter class) **disables its own tick** in
   `InitComponent` unless it is a culling emitter, and Dan's eight emitters are not. For a tick-disabled component
   the per-transform reverb lookup has no consumer (found; the runtime share of tick-disabled components is not
   measured).
6. **No asset or ini switch throttles it without changing the sound.** `bUseReverbVolumes` (no UPROPERTY; its
   setter `UseReverbVolumes` is called by no cooked Blueprint) and `MaxSimultaneousReverbVolumes=4` (`DefaultGame.ini`)
   can only turn reverb off. A component tick interval does not touch `OnUpdateTransform`. The game's own
   two-bucket AkComponent tick stagger (below) is dead code and also only covers `TickComponent`.
7. **Recommended patch (design only): R1, gate the reverb lookup call inside `UpdateGameObjectPosition`** (01.02
   call site 0x5337bd, 01.00 0x5339ad): skip it when the component's tick is disabled; otherwise run it at most every
   1/60 s per component. Expected: most of the 0.25-0.38 ms a frame of game-thread query time at 237 FPS (and the
   `TArray` / hash work around it), no audible change. Then **R2** (RenderAudio at most every 1/120-1/60 s) as an
   A/B for the `AK::EventManager` share, and **R3** (`SetPosition` rate limit) only if R2 shows the cost is per
   message.
8. **R1: fix built `03a1646` (2026-11-26, `GOW3_AK_REVERB_GATE`, card ue4/ak-reverb-gate, §8):** 1 = R1a, 2 = R1a + R1b,
   default off; not run in the game yet.

## 1. The functions (01.02 addresses; 01.00 = 01.02 + 0x1f0 for AkAudio code, - 0x2dc0 for Engine / Wwise SDK)

All matched against the 2018.1.6 source (`AkComponent.cpp`, `AkAudioDevice.cpp/.h`, `AkLateReverbComponent.cpp`);
offsets from the UHT property params in the eboot (name string -> param block -> offset / SetBit function).

| 01.02 | 01.00 | Function | Evidence |
|---|---|---|---|
| 0x533930 | 0x533b20 | `UAkComponent::OnUpdateTransform` (virt[140]) | calls `USceneComponent::OnUpdateTransform` 0x1f16680 (SceneComponent virt[140], new), then `if (!IsDefaultListener [+0x2a8]) jmp UpdateGameObjectPosition` (tail jump 0x533957: why the CSV shows 0x1f17180 as its caller). **Confirmed** |
| 0x533680 | 0x533870 | `UAkComponent::UpdateGameObjectPosition` | `FAkAudioDevice::Get` (0x51d230); `bIsActive` (bit 0x10000 of +0xa8); `AllowAudioPlayback` (0x280c6e0); `UpdateSpatialAudioRoom` (0x533ab0); `GetLocationFrontUp` (0x530e70); `FAkAudioDevice::SetPosition` inlined: `m_bSoundEngineInitialized` (byte 0x57f8f98), `bUseSpatialAudio` (+0x238) ? `AK::SpatialAudio::SetPosition` (0x3575170) : `AK::SoundEngine::SetPosition` (0x3446000); `CurrentSoundPosition` stored at +0x34c..0x36f; then `if (bUseReverbVolumes [+0x348] && MaxAuxBus [device+0x169]) UpdateAkLateReverbComponentList(ComponentToWorld.Translation)` at **0x5337bd**. **Confirmed** |
| 0x51e6a0 | 0x51e890 | `UAkComponent::UpdateAkLateReverbComponentList(FVector)` | `FindLateReverbComponentsAtLocation(Loc, GetWorld(), -1)` (0x524d40), then the add / fade-in / fade-out pass over `ReverbFadeControls` (TArray at +0x320, 32-byte elements); aux bus id from `AuxBus` (+0x240 -> +0x30) or `GetIDFromString` (0x523650). **Confirmed** |
| 0x524d40 | 0x524f30 | `FAkAudioDevice::FindPrioritizedComponentsAtLocation<UAkLateReverbComponent>` (via `FindLateReverbComponentsAtLocation`) | `TMap<UWorld*, ...>::Find` (pointer hash), walk of the priority list (`NextLowerPriorityComponent` +0x268): for each component, `bEnable && !IsRunningCommandlet` (+0x238 bit 0, byte 0x584bd67), `ParentVolume` (+0x270) `->EncompassesPoint(Loc, RADIUS)`, `bEnable` again, add; `depth` in r9d (-1 = all). The room instance is 0x525460 (depth 1, from `UpdateSpatialAudioRoom`). **Confirmed** |
| 0x27fe360 | 0x27fb5a0 | `AVolume::EncompassesPoint(Point, SphereRadius, OutDistance)` | `BrushComponent` (+0x340) `->GetSquaredDistanceToCollision` (vtable +0x698), the PhysX read lock the CSV counts; sqrt to `*OutDistance`; `Dist >= 0 && Dist <= R^2`. **Confirmed** |
| 0x533380 | 0x533570 | `UAkComponent::TickComponent` (virt[100]), **modified by the game** | see §2 |
| 0x533800 | 0x5339f0 | `UAkComponent::BeginPlay` (virt[97]) | `UActorComponent::BeginPlay` (0x1e928b0), `UpdateGameObjectPosition`, `UpdateAkLateReverbComponentList` (0x533827), `ForceCurrentToTargetValue` loop, `SetAttenuationScalingFactor` (`AK::SoundEngine::SetScalingFactor` 0x34463f0), then the game's bucket assignment (+0x370). The brief's "0x53382c in `AkComponent::virt[97]`" is this direct call: ~0.5-0.9 component spawns a frame while swinging, none when static. **Confirmed** |
| 0x533000 | 0x5331f0 | `UAkComponent::ApplyAkReverbVolumeList(float)` | fade update / remove / sort of `ReverbFadeControls`; `SetAuxSends` inlined: `AK::SpatialAudio::SetEmitterAuxSendValues` (0x35750d0) or `AK::SoundEngine::SetGameObjectAuxSendValues` (0x344bd50), **only if `NeedToUpdateAuxSends`** |
| 0x51e210 | (not mapped) | `AkComponentOcclusionObstructionService::Tick` (2018.1.5 shape) | `RefreshObstructionOcclusion` 0x56c580 when `OcclusionRefreshInterval > 0` or clearing; traces on the world clock |
| 0x521e80 | 0x522070 | `FAkAudioDevice::Update(float)` (the `FTicker` delegate; one relocated slot 0x4ead260) | `m_bSoundEngineInitialized`; the VR-focus suspend block (`Suspend` 0x3463980 / `WakeupFromSuspend` 0x34639a0, `m_isSuspended` +0x168); **`AK::SoundEngine::RenderAudio(true)` at 0x521edf** (0x3445fb0; 01.00 0x5220cf -> 0x34431f0); `return true`. **Confirmed** |

Named Wwise SDK entry points (from their integration call sites; the SDK area 0x343f000-0x364d230 has no strings):
`IsInitialized` 0x3444dc0, `RenderAudio` 0x3445fb0, `SoundEngine::SetPosition` 0x3446000 (01.00 0x3443240),
`SpatialAudio::SetPosition` 0x3575170 (01.00 0x35723b0), `SetScalingFactor` 0x34463f0,
`SetGameObjectAuxSendValues` 0x344bd50, `SpatialAudio::SetEmitterAuxSendValues` 0x35750d0.
`SpatialAudio::SetPosition` validates the transform (`isfinite`, unit vectors; else `AK_InvalidParameter` 0x1f)
and **queues a 0x36 message** in the audio manager's queue (reserve 0x3468b50, fill, `lock dec`): no geometry work
on the game thread. **Found.**

UAkComponent fields used (01.02 = 01.00, same engine layout): `bUseSpatialAudio` +0x238 (constructor default **1**,
as in 2018.1.6's in-class initializer; no cooked asset overrides it: the name occurs in no package), `bUseReverbVolumes`
+0x348 (default 1, not a UPROPERTY), `OcclusionRefreshInterval` +0x288 (default 0.2), `AttenuationScalingFactor`
+0x284, `IsDefaultListener` +0x2a8, `ReverbFadeControls` +0x320/+0x328, `CurrentSoundPosition` +0x34c,
`bAutoDestroy` +0x349, `bStarted` +0x34a, the game's bucket +0x370 and accumulated delta +0x374. From
`UActorComponent`: `IsComponentTickEnabled()` = `PrimaryComponentTick.TickState != Disabled` = **byte +0x3f != 0**
(0x1e92e20, the `IsComponentTickEnabled` native's callee).

## 2. The call graph per frame (game thread)

**A. Per transform update of each active, registered AkComponent** (`USceneComponent::PropagateTransformUpdate`
0x1f170c0 calls virt[140] at 0x1f1717a when `bWantsOnUpdateTransform`; reached from movement, attachment and
skeletal-mesh bone updates: the CSV chains go through `SkeletalMeshComponent` 0x1f2e236 and nested child-transform
updates):

```
OnUpdateTransform 0x533930
  -> UpdateGameObjectPosition 0x533680                      (not for the default listener)
       UpdateSpatialAudioRoom 0x533ab0 -> FindRoom...(depth 1) 0x525460   (SV: no enabled rooms -> 0 queries)
       AK::SpatialAudio::SetPosition 0x3575170              1 queued message, every update (no "has moved" check)
       UpdateAkLateReverbComponentList 0x51e6a0 (site 0x5337bd)
         -> FindLateReverbComponentsAtLocation 0x524d40
              -> AVolume::EncompassesPoint 0x27fe360 x M   M = enabled late reverbs in the world (SV: 10)
                   -> BrushComponent::GetSquaredDistanceToCollision -> PhysX read lock + point distance
         TArray alloc / free, fade-control add / mark
```

**B. Per tick of each tick-enabled AkComponent** (`TickComponent` 0x533380, TG_DuringPhysics):

```
if !AK::SoundEngine::IsInitialized() return
[game addition] if stagger flag (0x57f900c) && frame bucket (0x57f9014) != this->bucket (+0x370):
                    this->+0x374 += DeltaTime; return          (dead: see below)
DeltaTime += this->+0x374; this->+0x374 = 0
UActorComponent::TickComponent (Blueprint ReceiveTick)
if IsDefaultListener && HasMoved: UpdateGameObjectPosition      (the listener only: 0.3-0.8 a frame)
if bUseReverbVolumes && MaxAuxBus: ApplyAkReverbVolumeList      (aux sends only when changed)
ObstructionService.Tick(..., OcclusionRefreshInterval)         (traces on a timer; values only when changed)
if !CallbackManager->HasActiveEvents (mutex) && bAutoDestroy && bStarted: DestroyComponent
```

**C. Once per frame:** `FAkAudioDevice::Update` -> `RenderAudio(true)`: signals `AK::EventManager`, which processes
the message queue (study-deck-other-threads.md §1.2: wakes = 93.75/s audio buffers + one per game frame).

**The game's tick stagger (found, dead code).** The 01.02 `TickComponent` has an addition not in the 2018.1.6
source: with the byte 0x57f900c set, a component ticks only when the global frame bucket 0x57f9014 equals its own
bucket (+0x370), accumulating the skipped DeltaTime in +0x374. `BeginPlay` assigns the bucket to the less used of
two (counters 0x57f90c0/0x57f90c4; `EndPlay` virt[98] 0x533910 decrements). The setter 0x52d6f0
(`mov [0x57f900c], sil`) and the frame-parity advance 0x52d700 (`++[0x57f9010]; [0x57f9014] = it & 1`) have **no
caller, no relocated slot and no other RIP reference in the image** (byte scan of every rip-relative operand); the
flag is in .bss, so it stays 0. Enabling it would halve `TickComponent` work only: not the hot path (A).

## 3. The Wwise calls per frame (SV Trolls Head, from the CSV and the code)

| Call (game thread) | Per frame, static (237 / 60 FPS) | Swinging | Source |
|---|---|---|---|
| `EncompassesPoint` = PhysX read (reverb) | 932 / 942 | 1,287 (237) / 1,193 (60) | CSV `reverb/transform` chains |
| `SpatialAudio::SetPosition` (queued) | ~93 (= queries / 10) | ~120-130 | one per reverb lookup, same branch [found] |
| Reverb lookups from `BeginPlay` (new components) | 0 | 0.5 (237) / 0.9 (60) spawns, 20 queries each | CSV |
| Listener `UpdateGameObjectPosition` from tick | 0.3 | 0.4-0.8 | CSV `reverb/tick` / 10 |
| Occlusion line traces (`ObstructionService`, timed) | 2.7 / 8.4 (~640 / ~500 per s) | 4.3 / 8.8 | CSV chain via 0x533537 |
| `SetGameObjectAuxSendValues` / `SetEmitterAuxSendValues` | only while a reverb fade runs (FadeRate default 0.5/s = 2 s fades) | same | code |
| Occlusion / obstruction values | only while their fade runs (rate 2/s) | same | code |
| `RenderAudio` | 1 | 1 | code |
| Room lookups (`FindRoom...`, PhysX) | 0 (SV rooms disabled) | 0 | CSV; the sublevel's 57 rooms `bEnable = False` |

Game-thread query time of the reverb chain (tool, issuer group "audio"): 0.253 ms a frame at 237 static, 0.328 at
60 static, 0.38 swinging at 237 (study-sv-hit-effects.md). Not included: the `EncompassesPoint` / map / `TArray`
work outside the lock and the `SetPosition` message cost.

`AK::EventManager` CPU (CSV cpu rows): 263 ms/s at 237 static, 370 at 196 FPS swinging, 106 at 60 static, 158 at 60
swinging. Static fit: **52.8 ms/s + 0.887 ms per game frame**. The per-frame part is either the per-RenderAudio wake
(message processing pass, end-of-frame work) or the ~93 position messages themselves (a spatial-audio emitter with
early reflections can recompute paths on a position change: Dan's emitters set `EarlyReflectionAuxBus = Reflect`,
`EnableSpotReflectors = True`, and SV has 57 `AkSurfaceReflectorSetComponent`s) [inferred, not separable from this
data: both scale with the frame rate].

**Where the ~93 updates a frame come from (found, partial).** Dan's `BP_df_character` has eight `BP_AkComponent_C`
emitters (`AkComponent_Arm_Left/Right`, `Body`, `Feet_Left/Right`, `Jaw`, `Magic`, `Shield`; `OcclusionRefreshInterval
= 0`); `BP_EntBase` (NPCs) has `AkComponent_Fire_Damage` (0.1 s occlusion); the AnimBlueprints of most characters
reference AkComponent (AnimNotify posts on attached emitters). The 92 emitters in `Level_08_SV_Audio` are static
(ambient loops) and do not update every frame. The split per actor needs a runtime count.

**Tick state of the hot components (found).** `BP_AkComponent::InitComponent` (called after `ReceiveBeginPlay`) runs
`SetComponentTickEnabled(true)` only for `IsCullingEmitter`; otherwise `SetComponentTickEnabled(false)`.
`IsCullingEmitter` is false in the class default and is not set in Dan's or `BP_EntBase`'s templates (the level's
culling emitters get it from their owners' construction scripts). Only `BP_AkComponent` (`InitComponent`,
`AutoPost`) and `ElephantDragon_rig_Blueprint` call `SetComponentTickEnabled` in the cooked Blueprints. So for Dan's
emitters `ApplyAkReverbVolumeList` never runs, and the ten-volume lookup on each of their transform updates only
fills a list nobody reads. `ReverbFadeControls` (+0x320/+0x328) is touched only by the constructor, `BeginPlay`,
`UpdateAkLateReverbComponentList` and `ApplyAkReverbVolumeList` in the AkAudio code (operand scan 0x51d000-0x53e000;
game code outside AkAudio not scanned).

## 4. Switches without code (none usable)

| Property / setting | Where | Effect | Verdict |
|---|---|---|---|
| `bUseReverbVolumes` (+0x348), setter `UseReverbVolumes` (exec 0x614910 / 0x6181d0) | not a UPROPERTY; no cooked package calls the setter | off = no reverb sends at all | removes reverb: rejected |
| `MaxSimultaneousReverbVolumes=4` | `OVERBITE/Config/DefaultGame.ini` `[/Script/AkAudio.AkSettings]` | 0 = no lookups and no sends | removes reverb: rejected |
| `OcclusionRefreshInterval` | named in ~200 Blueprints and 17 umaps (0.0 on Dan's emitters, 0.1 on `BP_EntBase`'s) | occlusion trace period | already timed; not the cost |
| `PrimaryComponentTick.TickInterval` / `SetComponentTickInterval` on AkComponents | none set in assets for AkComponents | throttles `TickComponent` only | does not touch §2 A; the hot components already do not tick |
| The game's tick stagger (0x57f900c) | dead code | `TickComponent` every other frame | same as above |
| `bEnableMultiCoreRendering=False` | `DefaultGame.ini` | Wwise rendering on one thread | unrelated to the per-frame part |

## 5. Patch proposals (designs, no code), ranked

**R1 (recommended first): gate the reverb lookup in `UpdateGameObjectPosition`.** Redirect the 5-byte call at 0x5337bd
(01.00 0x5339ad; the 27 bytes before it are identical in both builds, so a masked check like `level_hook.h` works:
verify the rel32 target 0x51e6a0 / 0x51e890) to a stub. Arguments: rdi = component, xmm0/xmm1 = location (must be
preserved for the tail jump).
- R1a (stateless, guest-side stub, no host call): `cmp byte [rdi+0x3f], 0; je skip; jmp UpdateAkLateReverbComponentList;
  skip: ret`. Exactly the same sound for tick-disabled components (their list has no reader). `BeginPlay`'s own
  call (0x533827) is not redirected, so a new component still gets its list (and the no-fade-in start) once.
- R1b (time gate for tick-enabled components): call the original at most every 1/60 s (or 1/30 s) per component,
  from a small host table keyed by the component pointer (no dereference beyond the byte above), or stateless:
  `((frame + (ptr >> 4)) % K) == 0` with K = ceil(fps / 60).
- Expected: the ~930-1,300 reads a frame drop to (ticking emitters only) / 4 at 237 FPS; up to ~0.25-0.38 ms a frame
  of game-thread time at 237, ~0.33 at 60 (R1a alone also saves at 60). The physx-queries stats show the result
  directly (same route, `--groups`).
- Risks: entering / leaving a reverb volume is detected up to 1/60 s later; fades take ~2 s (FadeRate 0.5): not
  audible. Edge case: a component whose tick is re-enabled later while it stands still keeps the list from its last
  lookup until it moves; no cooked Blueprint enables an AkComponent's tick after `InitComponent`. Volumes streamed
  out are only compared by pointer (`FadeControlUniqueId`), never dereferenced, so a later lookup is safe.

**R2 (A/B, for the `AK::EventManager` share): throttle `RenderAudio`.** Redirect the call at 0x521edf (01.00 0x5220cf)
to a stub that calls `RenderAudio(1)` only if >= 1/120 s (or 1/60 s) passed since the last call (host clock).
- Expected if the 0.89 ms per frame is per wake: `AK::EventManager` ~263 -> ~110-160 ms/s at 237 FPS (worth more on
  the 15 W Deck than on the PC). If it is per message, no change: that is the test.
- Risks: posted events, positions and RTPCs reach the sound engine up to 8-17 ms later (the PS4 ran 33 ms frames; a
  237 FPS frame is 4 ms); a 60 Hz throttle at 237 FPS puts ~4 frames of messages in one batch (~400 messages of
  ~0x30-0x40 bytes: small against Wwise's command queue, size to check in the eboot's init settings before
  building; Wwise waits for space rather than dropping). The suspend / wake-up block in the same function is
  unaffected. Messages queued in the last skipped frame wait one interval at most.

**R3 (only if R2 shows a per-message cost): rate-limit `SetPosition` per component.** In the same stub as R1, skip
`SpatialAudio::SetPosition` / `SoundEngine::SetPosition` (sites 0x533770 / 0x53377e; 01.00 0x533960 / 0x53396e)
when the last one for this component was < 1/60 s ago, store the transform in a host table keyed by the game object
id (= the component pointer, used only as a number), and flush pending entries once a frame before `RenderAudio`.
- Risks: a flush for an id that was unregistered in between is rejected by Wwise (harmless); an id reused by a new
  component gets one stale position until its own first update. Wwise renders every 10.67 ms (512-sample buffers),
  so positions faster than ~94 Hz are already coalesced; a 60 Hz rate is ≤ 17 ms old. No doppler: Wwise 2018.1 and
  the integration derive no velocity from positions. AnimNotify posts use the last sent position (≤ 17 ms old).
- More moving parts than R1 / R2 (the flush, the table): last.

**Rejected:** a component `TickInterval` for AkComponents (asset / CDO edit or hook): it does not reach the
`OnUpdateTransform` path, and the hot emitters already do not tick. Turning on the game's dead tick stagger: same.
`UseReverbVolumes(false)` / `MaxSimultaneousReverbVolumes=0`: removes reverb. A position "has moved" dedupe in
`UpdateGameObjectPosition`: socket emitters move every frame, little gain.

**Order for runs (one change per launch):** R1a (dev build, physx-queries stats on, same SV route: the audio group
should drop by the tick-disabled share; listen at the Trolls Head: footsteps / voice reverb unchanged), then R1b,
then R2 (cpu rows of `AK::EventManager`, 237 and 60 FPS), R3 only if needed. Each as a switch, default off until the
user's go.

## 6. Both game versions

Masked search (rel32 call / jmp targets and RIP displacements wildcarded, `masked.py`) of the 01.02 bodies in the 01.00
image, one hit each: AkAudio code at **+0x1f0** in 01.00 (0x533680 -> 0x533870, 0x533930 -> 0x533b20, 0x533380 ->
0x533570, 0x533800 -> 0x5339f0, 0x51e6a0 -> 0x51e890, 0x524d40 -> 0x524f30 (a second hit at 0x525650 is the room
instance), 0x521e80 -> 0x522070, 0x533000 -> 0x5331f0, 0x52d6f0 -> 0x52d8e0, 0x52d700 -> 0x52d8f0); Engine and the
Wwise SDK at **-0x2dc0** (`EncompassesPoint` 0x27fb5a0, `RenderAudio` 0x34431f0, `SoundEngine::SetPosition`
0x3443240, `SpatialAudio::SetPosition` 0x35723b0). Call sites checked by byte and target: 0x5339ad -> 0x51e890,
0x5220cf -> 0x34431f0, 0x533960 -> 0x35723b0, 0x53396e -> 0x3443240, 0x533b47 (jmp) -> 0x533870. The field
offsets are the same (same engine and plugin build).

## 7. Open points

- The share of the ~93 updates a frame from tick-disabled components (sets R1a's gain): the counter is built (§8:
  dev build, `GOW3_PHYSX_QUERY_STATS=1` with `GOW3_AK_REVERB_GATE=1` or `2`); needs a counting run.
- Whether `AK::EventManager`'s per-frame 0.89 ms is per wake or per message (R2 A/B).
- The command-queue size in the game's `AkInitSettings` (before R2 / R3).
- Other levels: M is the enabled late-reverb count of the loaded audio sublevels (24 audio umaps have
  `AkLateReverbComponent`; levels with enabled `AkSpatialAudioVolume` rooms also pay the room lookup).

## 8. R1: fix built (2026-11-26)

Card [ue4/ak-reverb-gate](../patches/ue4/ak-reverb-gate.md); code `src/ak_reverb_hook.h` (sites, stub, table),
`src/runtime_ak_reverb_gate.c` (helper), `install_ak_reverb_gate` in `src/probe.c`; test `ak-reverb-gate-test`.
Release and dev builds. **Fix built `03a1646`; not run.**

- **Switch** `GOW3_AK_REVERB_GATE`, read once at start: 0 / unset = off (nothing patched), 1 = R1a, 2 = R1a + R1b.
  Start-up line `Wwise reverb gate: off (...)`, `... R1a, reverb lookup skipped when the AkComponent's tick is
  disabled (GOW3_AK_REVERB_GATE=1; game build 01.02; 1 of 1 sites matched: UpdateGameObjectPosition's call at
  0x5337bd to UpdateAkLateReverbComponentList 0x51e6a0, through a 21-byte stub, no host call; ...)`, or
  `unavailable, nothing patched (01.00: <reason>; 01.02: <reason>)`.
- **The +0x3f byte (confirmed in code, both builds):** `UActorComponent::PrimaryComponentTick` is at +0x30 and this
  build's FTickFunction has `bool bRegistered` +0xd, `bool bWasInterval` +0xe, `ETickState TickState` +0xf
  (0 Disabled, 1 Enabled, 2 CoolingDown), so +0x3f is TickState: `SetComponentTickEnabled` (01.02 0x1e92c90, 01.00
  0x1e90010) tests bCanEverTick (+0x3c bit 1) and `IsTemplate`, then calls `SetTickFunctionEnable(this + 0x30)`
  (0x2729750 / 0x2726980), which tests +0xd (registered), stores the new state at +0xf and sets
  LastTickGameTimeSeconds (+0x3c of the tick function) to -1 when disabled; `IsComponentTickEnabled` (0x1e92e20 /
  0x1e901a0, one match each by bytes) is `TickState != 0`. A Disabled tick function is not in the level's enabled
  list, so `TickComponent` and its `ApplyAkReverbVolumeList` cannot run: R1a skips only then (CoolingDown, an
  interval tick, still ticks and keeps the lookup).
- **Stub:** R1a `cmp byte [rdi+0x3f], 0; je ret; jmp UpdateAkLateReverbComponentList` (21 bytes, no host call).
  R1b: the same test, then rdi / xmm0 / xmm1 saved, `runtime_ak_reverb_gate(component, tick state)`, restored, jump
  or return. Per component a 64-bit word `pointer tag | time` in a 2-way, 4,096-set table; lookups at least
  16.69 ms apart (QPC). Threads: every reverb-chain query in the 2026-11-26 CSV is on the game thread; the table is
  lock-free anyway (relaxed loads / stores; a race costs an extra lookup or one skip of at most the interval).
- **Cost** (`ak-reverb-gate-test`, hot caches): unpatched call 3.2-3.4 ns; R1a skip 2.4-2.6 ns, pass-through
  3.4-3.6 ns; R1b gated skip 17.8 ns (QPC). At ~93 calls a frame that is < 2 us a frame against the 0.25-0.38 ms
  of queries.
- **Counting run** (dev build, `GOW3_PHYSX_QUERY_STATS=1` plus `GOW3_AK_REVERB_GATE=1` or `2`): every call reaches the
  helper and is counted per frame as `ak_reverb_lookup` / `ak_reverb_skip_tick` / `ak_reverb_skip_time` (CSV frame
  rows; the run log's `PhysX query stats: Wwise reverb gate per frame: ... (N% skipped)`; `physx_queries.py` prints a
  `Wwise reverb gate` line per window). The audio issuer group's queries per frame should fall by the skipped share.

## Sources

- Wwise 2018.1.6.6858 UE 4.21 integration as vendored in
  [Volvary/ChessGame](https://github.com/Volvary/ChessGame) (`Plugins/Wwise/Source/AkAudio/`: `AkComponent.cpp`
  `TickComponent`, `OnUpdateTransform`, `UpdateGameObjectPosition`, `UpdateAkLateReverbComponentList`,
  `ApplyAkReverbVolumeList`, `BeginPlay`; `AkAudioDevice.cpp` `Update`, `SetPosition`, `SetAuxSends`,
  `FindPrioritizedComponentsAtLocation`; `AkLateReverbComponent.cpp`; `AkOcclusionObstructionService.cpp`), found with
  `gh search code UpdateAkLateReverbComponentList`; cross-checked against
  [jazzlost/AkMIDI](https://github.com/jazzlost/AkMIDI) `UE4.21/AkMIDI_Wwise2018.1.9/Source/AkAudio/Private/AkAudioDevice.cpp`.
- The eboot (01.02 `out/eboot.elf`, 01.00 `image_0100.bin`) and the 01.02 paks, as listed under Inputs.
- `user/logs/physx-queries/physx-queries-20261126-020246.csv` (fkey rows: every 10th frame and the slow 3%).
