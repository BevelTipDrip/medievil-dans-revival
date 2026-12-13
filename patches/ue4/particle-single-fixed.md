---
id: particle-single-fixed
title: GPU particle fixed step in the single pass (eboot patch, GOW3_PARTICLE_SINGLE_FIXED)
digest: "Removed eboot patch keeping 1/30 s steps in the single pass, not single-particle-pass: it caused a map fog wedge, the flip guard suffices; retry on flag-8 bugs."
area: ue4
status: reverted
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - b3c01fd965
files:
  - patches/MediEvil.xml
  - scripts/graphics_options.py
  - run.py
  - scripts/patches.py
  - launcher/medievil_launcher.py
  - tests/test_particle_fixed_step.py
symbols:
  - REMOVED_PATCHES
switches: []
tests:
  - test_particle_fixed_step
docs:
  - plan-linux-deck/plan-linux-deck-57-stage-a-per-packet-a1.md#particle-fix-1-2026-11-05-2110-2128-build-49291f3-particlefix-log-datadeck-particlefix-1log
  - plan-linux-deck/plan-linux-deck-57-stage-a-per-packet-a1.md#particle-fix-2-the-guard-alone-2026-11-06-build-49291f3-particlefix
  - study-particle-fixed-step.md#the-change
  - study-particle-fixed-step.md#the-emitters-per-frame-data-game-thread-code
depends_on:
  - "[[single-particle-pass]]"
related:
  - "[[particle-flip-guard]]"
checked: 2026-12-11
---
## What it does

Eboot patch "GPU particle fixed step in the single pass", 5 writes per build. The game thread's per-frame data
(0x2383a36 / 0x2383a5c, 01.00) always plans with the registered 1/30 constant (0x3e2461c) instead of the cvar. The
first `ExecuteSimulationCommands` call gets `bUseFixDT = 1` in its three collision variants (`seta al` -> `mov al, 1;
nop`). Image offsets; the XML adds the 0x400000 base. With the single pass on, the 12 flag-8 systems (of 174 GPU
systems) (`LocalVectorField.bUseFixDT`: `PS_air_sparkles`, leaves, fluff) keep 1/30 s steps
in one pass. Switch: `GOW3_PARTICLE_SINGLE_FIXED=1` / `0` (run.py, extra-env.txt). It is not in switches.tsv
because it is a Python-only key. Unset, the launcher's Patches page decides (`isEnabled="false"`).

## Invariants

- With the cvar at its 1/30 default every patched value equals the stock one, so the live A/B (menu, toggle file
  8192) still compares with the stock game.
- Each line has `Original` bytes. `patches.py` (`original_mismatches`) skips the patch on another build. 01.02 is the
  same at +0x2dd0, with the constant at 0x3e276dc.
- All three collision variants' `seta` sites must be patched together, or some emitters take the variable pass.
- Without the single pass on it changes nothing.

## Interactions

- single-particle-pass: needed for any effect.
- particle-flip-guard: the real fix for the torch and the crypt floor. With the guard, this patch adds nothing.

## Evidence

- Particle fix 1 (Deck, `data/deck-particlefix-1.log`): applied together with the guard ("Patches: ... 'GPU
  particle fixed step in the single pass'"), sim runs 1.00. The torch and the floor were right, but that is the
  guard's doing (guard off brought both back).
- Particle fix 2 (same build, without this patch): the user, "the torches still worked", "the crypt floor looks
  fine". So the patch is not needed.

## History and pitfalls

- **Removed 2026-12-11: it caused the map screen's "exploded vertex"**, a pale fog wedge with hard diagonal edges
  over part of the screen (the user: five launches with it off, never; on again, at once). It had stayed available
  in the launcher (shown with the flip guard) and was on in the user's settings. The wedge showed on about one
  frame in eight (the user's RenderDoc and F12 hit rate) at ~200 FPS, close to the share of frames on which a
  1/30 s step lands; on those the fog voxelization drew the map's cloud particles from state that did not match
  (inferred: the patched steps and the single pass with the flip guard disagree on which state pair is current).
  Rarely seen after a long wait on the menu [not explained; possibly the cloud emitter's spawn timing]. The hunt
  first blamed warmed pipelines (most exploded vertices were that: pipeline-warmup), then NaN particles
  (gs-nan-position, reverted), and a replay of a capture without the step looked clean. Removed from
  patches/MediEvil.xml (both builds), the `GOW3_PARTICLE_SINGLE_FIXED` switch from run.py / graphics_options.py
  and the launcher's row; `REMOVED_PATCHES` (patches.py) drops the name from saved selections, which would
  otherwise stop the start (`compile_patches` raises on an unknown name).

- **Returned 2026-12-12 (the user): the wedge is back on the map screen** with the current builds (release exe
  built 2026-12-11 22:27, source faa5eb8 plus later uncommitted dev tooling), with this patch absent from every run's
  patch list since 07038ba and `perf_particle_single_pass=1` (FixDeltaSeconds 0). At the same time a persistent
  frame-time jitter appeared in areas that were flat; the 2.5.0 release in three runs had neither. So the patch
  was one way to produce the wedge, not the only one; the cause of the return is open (found: not this patch).

- 2026-12-13: a test with the patch put back (working-tree revert of 07038ba, not committed) did not apply it
  (run log 57 writes: the launcher's saved selection lacked it), so whether its removal causes the jitter in
  [[graveyard-static-jitter]] is still untested.

- Built from the hypothesis that the crypt ember was `PS_air_sparkles` (flag 8) losing its 1/30 s steps. The
  ember turned out to be the same lost update as the torch, a flip without a simulation.
- Dropped because it costs the flag-8 emitters their look-ahead step (they move in 1/30 s steps, a possible judder
  above 30 FPS on fast sparkles [inferred]) and saves nothing measurable over the guard.
- Worth retrying only if a flag-8 emitter (sparkles, leaves, fluff) is seen moving at the wrong speed with the single
  pass and the guard on. Compare at second word `0` vs `8192`.
