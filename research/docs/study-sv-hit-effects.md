# Study: what the Sleeping Village's wall swinging costs (PhysX query stats v2, 2026-11-26)

Status: found (one dev-build run, 2026-11-26 02:02-02:11, `user/logs/physx-queries/physx-queries-20261126-020246.csv`,
tool `research/tools/physx_queries.py`, card `research/patches/tooling/physx-queries.md`). Parent: P18 in
[plan-work-queue.md](plan-work-queue.md); before: [study-sv-vs-other-level.md](study-sv-vs-other-level.md).

Route (the user): Trolls Head wall spot. 237 FPS: steady, wall swinging (~186-248 s), static (~249-303 s). Then a 60
FPS lock: static, swinging (~408-441 s), static, swinging (~462-468 s), static (~471-513 s). The user's trigger: the
sword hits walls and props that are sound sources; it clips through geometry, so one swing gives many hits
(screenshots 2026-11-26); CPU usage 28-30% -> 55% at 237, 10% -> 15% at 60.

## Results

**Game-thread collision queries happen per frame, not on a timer.** ~1,050 per frame static and 1,300-1,700
swinging, the same at 237 and at 60 FPS; per second they scale with the frame rate (8x the PS4's 30 at 237).

| Game thread, per frame (237 FPS) | Static: calls / ms | Swinging: calls / ms |
|---|---|---|
| Character movement (Dan's and the NPCs' capsule sweeps) | 72 / 0.53 | 75 / 0.62 |
| Audio (Wwise AkComponent: occlusion / obstruction traces, ~0.27 us each) | 940 / 0.25 | 1,314 / 0.38 |
| Blueprint traces | 7 / 0.03 | 13 / 0.06 |
| Foliage / particle / skeletal physics | 17 / 0.02 | 22 / 0.07 |
| Spring arm (camera) | 5 / 0.04 | 4 / 0.03 |
| **All** | **1,047 / 0.87** | **1,434 / 1.16** |

So by time character movement is the largest issuer and audio second; by calls audio is ~90% (the first run's
"90%" was calls, not time). AI path queries: ~2 per frame, all from `BP_EntBaseController_C`.

**The slow frames while swinging (237 FPS, 186-248 s):** median 4.99 ms, slowest 1% 7.82 ms, slowest 0.1% 9.01 ms
(max 11.6). Game-thread collision only +0.2-0.3 ms of that. What grows with them is the hit effects: sound posts
0.85 -> 1.71 -> 2.85 per frame and particle spawns 0.37 -> 0.85 -> 1.38 (median -> 1% -> 0.1%), from
`BP_WeaponBase_C::GenerateHit` (SpawnEmitterAtLocation), `BP_Weapon_BroadSword_C::Audio` and
`BPFL_AudioMaterials_C::PostMa...` (PostAkEventWithMotion). The calls themselves are cheap (Blueprint natives
0.03-0.08 ms per frame); the cost is the work they start, on many threads:

| CPU ms per second (237 FPS) | Static | Swinging |
|---|---|---|
| UE4 RenderThread | 281 | 578 (x2.1) |
| TaskGraph workers (HP 4 / HP 5 / NP 0) | 87 / 44 / 62 | 186 / 137 / 143 (x2-3) |
| Port stage B (gow3:DrawRec) / recorder (gow3:VkRecorder) | 548 / 543 | 775 / 766 (x1.4) |
| Port stage A (shadPS4:GpuCommandProcessor) | 363 | 519 (x1.4) |
| Wwise (AK::EventManager) | 263 | 370 (x1.4) |
| Presenter (shadPS4:PresentThread) | 63 | 144 (x2.3) |
| Game thread (main) | 746 | 894 (x1.2) |
| All threads (1000 = one core) | 4,723 | 6,914 |

At 60 FPS the per-frame costs are the same and per-second CPU about a quarter; swinging raises the same threads
by the same ratios (RenderThread x2.0, Wwise x1.5, stages A / B x1.35-1.4).

## Reading

- The 0.1% lows while swinging come from bursts of hit effects (many hits per swing: clipping, both swing
  directions, sound-source props) and the multi-thread work each burst starts: particle systems (RenderThread,
  workers, more draws for stages A / B), new sound voices and their emitters' per-frame occlusion traces.
- In a static view the per-frame baseline (collision ~0.87 ms of the game thread's ~3.1 ms) is the same at any
  frame rate; it is "a lot calculated every frame" (the user), not a burst.

## Candidates (proposals only)

1. **Fewer hit effects per swing** (the cause of the bursts): de-duplicate in the game's hit logic, e.g. one
   effect (sound + emitter) per surface per weapon swing or per ~30 ms, in `BP_WeaponBase_C::GenerateHit` /
   `BP_Weapon_BroadSword_C::Audio` (Blueprint bytecode patch, like the Grain Grinder plan). Needs the hit path read
   first: is the duplicate count from clipping, both swing directions, or per-frame overlap? **Read in
   [study-sword-hit-effects.md](study-sword-hit-effects.md) (2026-11-26):** mostly a per-tick repeat of the
   "approximated" effect for 50 ms per contact (frame-rate dependent); patch E1 proposed there.
2. **Audio occlusion at a fixed rate** (0.25-0.38 ms per frame at 237): refresh each emitter's occlusion at e.g. 30
   or 60 Hz instead of every frame; the code (AkComponent -> 0x51e6a0 -> 0x524d40 -> trace wrapper 0x27fe360) still
   has to be identified against the Wwise UE4 integration of UE 4.21.
3. Character movement (0.53-0.66 ms per frame): inherent per-frame integration; no cheap cut.
