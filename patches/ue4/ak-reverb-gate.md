---
id: ak-reverb-gate
title: "Wwise reverb gate (GOW3_AK_REVERB_GATE, R1): the per-transform reverb-volume lookup skipped for tick-disabled AkComponents (1), and at most once per 1/60 s for ticking ones (2)"
digest: The stub must keep rdi and the FVector (xmm0, xmm1), rsp 16-aligned, and skip only at tick state 0; any byte check failing for a build patches nothing.
area: ue4
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - 03a1646
files:
  - src/ak_reverb_hook.h
  - src/runtime_ak_reverb_gate.c
  - src/runtime_ak_reverb_gate.h
  - src/probe.c
  - src/runtime_physx_queries.c
  - src/runtime_physx_queries.h
  - gpu/CMakeLists.txt
  - tests/test_ak_reverb_gate.c
  - tests/test_physx_queries.c
  - research/tools/physx_queries.py
symbols:
  - medievil_ak_reverb_builds
  - medievil_ak_reverb_find
  - medievil_ak_reverb_check
  - medievil_ak_reverb_build_stub
  - medievil_ak_gate_should_run
  - install_ak_reverb_gate
  - runtime_ak_reverb_gate
  - runtime_ak_reverb_gate_start
  - runtime_physx_queries_count
  - runtime_physx_queries_active
switches:
  - GOW3_AK_REVERB_GATE
tests:
  - ak-reverb-gate-test
  - physx-queries-test
docs:
  - study-wwise-per-frame.md#5-patch-proposals-designs-no-code-ranked
  - study-wwise-per-frame.md#8-r1-fix-built-2026-11-26
  - study-wwise-per-frame.md#2-the-call-graph-per-frame-game-thread
depends_on: []
related:
  - "[[physx-queries]]"
  - "[[game-update-0102]]"
  - "[[dev-tools-build]]"
checked:
---
## What it does

`UAkComponent::UpdateGameObjectPosition` (01.02 0x533680, 01.00 0x533870) runs on every transform update of an
AkComponent and ends with `UpdateAkLateReverbComponentList` (one `AVolume::EncompassesPoint` PhysX read per enabled
late-reverb volume: SV ~93 updates x 10 volumes a frame, 0.25-0.38 ms of the game thread at 237 FPS). Its list is read
only by `ApplyAkReverbVolumeList` in `TickComponent`. The call's rel32 (01.02 0x5337bd, 01.00 0x5339ad) goes to a stub:
`GOW3_AK_REVERB_GATE=1` (R1a) returns without the lookup when the component's tick is disabled (byte +0x3f == 0; no
host call); `=2` (R1a + R1b) also runs a ticking component's lookup at most once per 1/60 s (host table). 0 / unset:
nothing is patched. Release and dev builds. One start-up line `Wwise reverb gate: ...` (state, game build, the site).

## Invariants

- Off (unset, 0, any other value): no stub, no byte of the image changes; the line says `off ... nothing patched`.
- Hooked only if, for one build, the 0x24 bytes before the call + `e8` (one match in each real image), the rel32
  target (01.02 0x51e6a0, 01.00 0x51e890), both prologues and `IsComponentTickEnabled` (01.02 0x1e92e20, 01.00
  0x1e901a0: `cmp byte [rdi+0x3f], 0; setne al`) match; else `unavailable, nothing patched (<build>: <reason>; ...)`.
- +0x3f = `PrimaryComponentTick` (UActorComponent +0x30) `.TickState` (FTickFunction +0xf; this 4.21 build has
  `bool bRegistered` +0xd, `bool bWasInterval` +0xe): `SetComponentTickEnabled` 0x1e92c90 tests bCanEverTick
  (+0x3c bit 1), then `SetTickFunctionEnable(this + 0x30)` 0x2729750 tests +0xd and writes +0xf (and
  LastTickGameTimeSeconds = -1 at +0x3c). Skip only on 0 (Disabled: not in the enabled tick list, no
  `ApplyAkReverbVolumeList`); 1 Enabled and 2 CoolingDown (interval ticks) count as ticking.
- The stub keeps rdi and the FVector (xmm0 = x, y; xmm1 = z) to the tail jump, calls the helper with rsp 16-byte
  aligned (push rdi + sub 0x20), VEX moves only. `BeginPlay`'s own lookup (its direct call, return 0x53382c) is not
  touched, so a new component gets its list (and its no-fade start) once.
- R1b table (`medievil_ak_gate_should_run`): 4,096 two-way sets of `tag << 32 | time` (64 KiB), keyed by the pointer
  (set + tag give back p >> 4 exactly below 2^48). A skip only when this pointer ran a lookup less than the interval
  ago (16.69 ms on Windows: QPC >> 7, ceil + 1 unit; CLOCK_MONOTONIC >> 13 on Linux). An address reused by a new
  component delays one lookup by at most the interval. Relaxed 64-bit loads / stores, no lock: a race loses an entry
  (an extra lookup) or keeps a stale one (one skip). Pointers below 64 KiB or above 2^48 are never gated.
- Counting (dev build, `GOW3_PHYSX_QUERY_STATS=1`): the stub calls the helper for every call (no tick test in the
  stub) and each outcome is a per-frame kind (8 `ak_reverb_lookup`, 9 `ak_reverb_skip_tick`, 10
  `ak_reverb_skip_time`). `install_ak_reverb_gate` must run after `install_physx_query_stats`. Release: no counting.

## Interactions

- physx-queries: the counting kinds (CSV v2 `meta,kinds` now 11; `physx_queries.py` reads the list and prints a
  `Wwise reverb gate` line with the share skipped; the run-log summary has the same line). Its audio issuer group is
  the query time this patch removes.
- game-update-0102: a row per build; 01.00's IsComponentTickEnabled is at -0x2c80 from 01.02 (not the Engine's usual
  -0x2dc0), found by its bytes (one match each).
- dev-tools-build: a game patch, outside `GOW3_DEV_TOOLS`; only the counting is dev-only.

## Evidence

- `ak-reverb-gate-test` (2026-11-26, dev and release trees): both real images match their own row only (pattern one
  hit each); every check fails on a one-byte change of a synthetic image; on guest-like code shaped like the call site:
  tick 0 skipped, 1 / 2 run, rdi / FVector intact through the helper; R1b with the real clock: gated at 0 and 8 ms,
  runs at 17.5 ms; 60 frames of 4.2 ms: 15 lookups, closest 16.80 ms apart; counting outcomes exact; table: 100 /
  1,000 components 75.0% skipped (ideal), 4,000 70.1%, 20,000 11.8% (evictions run), never a wrong or late skip.
  Cost a call (hot): unpatched 3.2-3.4 ns, R1a skip 2.4-2.6, R1a pass-through 3.4-3.6, R1b tick-off 2.4, R1b gated
  17.8 (the QPC read). `physx-queries-test` (gate kinds in the frame rows): passed.
- **Run (2026-11-26, Trolls Head).** Counting run (dev build, `=2`, 09:51): 97% of the lookups skipped (per frame
  112 tick off, 21 by the 1/60 s gate, 4 run); game-thread scene queries 1,047 -> 138 calm and 1,434 -> 162
  swinging per frame; audio query time 0.25 -> 0.05 ms calm, 0.38 -> 0.06 ms swinging; Wwise thread unchanged
  (positions still sent per update). Release A/B (A off 10:02, B `=2` 10:05, flip traces): calm p99 4.87 -> 4.53
  ms, frames over 5 ms 84 -> 24 a minute, over 6 ms 33 -> 16; B's last calm stretch flat at 237. Swinging: no clear
  change (1% low 134.1 vs 135.5 without B's heavier stretch; spikes come from the hit effects' load on other
  threads). One run each. The user (2026-11-26): keep it switchable in extra-env.txt (`GOW3_AK_REVERB_GATE=2`) until
  more testing; not a launcher default yet (overturned 2026-11-26: on by default from `647bcf6`, launcher >
  Performance `perf_reverb_gate`; History).

## History and pitfalls

- Design: study-wwise-per-frame.md R1 (static analysis, the physx-queries CSV of 2026-11-26 02:02: every reverb
  chain query on the game thread). R2 (RenderAudio throttle) and R3 (SetPosition rate) are separate, not built.
- Edge case kept from the study: a component whose tick is enabled again while standing still keeps the list of its
  last lookup until it moves; no cooked Blueprint enables an AkComponent's tick after `InitComponent`.
- **On by default since 2026-11-26** (the user): launcher > Performance > "Lighter sound reverb checks" (medievil.ini
  `perf_reverb_gate`, graphics_options.PERF_ON_SWITCHES: `GOW3_AK_REVERB_GATE=2`); unticked: nothing patched. A
  value in extra-env.txt still wins. The same commit makes E1 (`perf_hit_fx_once`, study-sword-hit-effects.md)
  a default-on Performance patch.
