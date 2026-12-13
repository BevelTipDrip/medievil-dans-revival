---
id: particle-curve-sync-compile
title: "Compile once-drawn programs synchronously: UE4 particle curve injection (torch flames, fork port #52), HDR UI composite LUT"
digest: Once-drawn programs (particle curve injection, HDR UI LUT) must be in MustCompileSync, or async compiles drop their draw for good; hashes fit this game build
area: stage-b
status: active
platforms: all
default_windows: on
default_deck: on
origin: "upstream PR #52 (Porticus 40d105e)"
class: M
commits:
  - f130b8de78
  - dd14bd3
files:
  - gpu/shadps4/video_core/renderer_vulkan/vk_pipeline_cache.cpp
symbols:
  - GetGraphicsPipeline
  - GetProgram
  - AsyncCompilation
  - TryPreparedPipeline
  - MustCompileSync
  - RefreshGraphicsStages
  - PipelineSelection::sync_all
switches:
  - GOW3_CURVE_SYNC
docs:
  - study-forks-survey/study-forks-survey-10-worth-porting-shortlist.md
  - study-forks-survey/study-forks-survey-11-unverified-open.md
related:
  - "[[lineage-draw-preparation]]"
  - "[[particle-bounds]]"
  - "[[particle-flip-guard]]"
  - "[[single-particle-pass]]"
  - "[[publish-graphics-empty]]"
checked: 2026-11-17
---
## What it does

On branch `upstream-ports` (from `deck-lab` `e2594e3`, 2026-11-12, for 2.3.0): `dd14bd3`, re-applied from `fork-ports`'s `f130b8d` unchanged. Upstream merged the same change on 2026-11-10 (PR #52, `e688328`); its file is identical to ours. Fix built, not run (overturned 2026-11-12: T-UP1 run, verified by the user; History). `dd14bd3` is on `deck-lab`'s first-parent line from 2026-11-12 (v2.3.0 and later) and so on every branch from it; not on `lab`. Earlier: only on branch **`fork-ports`**. Its write-up is
`research/docs/impl-fork-ports.md` section 2, which is on that branch only. `MustCompileSync(pgm_hash)` is true
for UE4's particle curve injection programs (vs `0x113f0c20873a7659`, ps `0x1b1e7c76d6a281d3`). For them,
`GetProgram` compiles on the spot instead of queueing, and `GetGraphicsPipeline` skips the async path for any
selection that uses one. Everything else stays async. `GOW3_CURVE_SYNC=0` (every branch with it) puts both back on the
async path. Each run prints `gow3: curve injection program 0x... ready synchronously (N ms)` once per program
compiled that way.

**2026-11-17 (copy-fault-trace, HDR work):** the list gained UE4's HDR UI composite LUT builder (ps
`0xc401ca35ab81eb39`), and a listed pixel program now makes every stage of its draw compile on the spot
(`PipelineSelection::sync_all`, set in `RefreshGraphicsStages` after the pixel stage binds, read in `GetProgram`). The
log line is now `gow3: listed|same-draw program 0x... ready synchronously (N ms)`. See
[hdr-output.md](../present/hdr-output.md) and study-hdr.md H6-H13.

## Invariants

- The injection draws run once at level load into `FParticleCurveTexture` (512x512), and nothing redraws it. A
  draw skipped while its pipeline compiles (`GetGraphicsPipeline` returns null) is lost for good. Any program of
  that "drawn once" kind needs the same exception: the list is closed. Listing the pixel program is enough since
  `sync_all` (2026-11-17); before it, every stage had to be listed (the curve entries list vs and ps).
- The hashes come from the shader code in the paks and match the user's CUSA11227 cache
  (`0x113f0c20873a7659_0.spv`, `0x1b1e7c76d6a281d3_0.spv`). A game build with other shaders silently loses the
  fix.
- The prepared-draw path (`TryPreparedPipeline`) hands out only pipelines already built. A missing curve pipeline
  falls through to the regular path, where the exception sits. Both paths are covered only while that stays true.
- It acts only while `AsyncCompilation()` is true (the in-game / launcher async shader setting on, compile workers
  present) and the draw is not tessellated or under shader collection: those cases already compile synchronously.
- The sync path is `async_shaders=0`'s path: it waits for a pending program. The warm-up keeps the first pipeline
  published for a key (`PublishFirst`), so a pipeline built here wins over a warm-up copy.

## Interactions

- Defaults: on, Windows and Deck (`GOW3_CURVE_SYNC` unset or anything but `0`; it acts only with async shaders on,
  the default). On `deck-lab` since 2026-11-12 (`dd14bd3`; releases from v2.3.0) and every branch from it; `lab`
  lacks it.
- particle-bounds, particle-flip-guard and single-particle-pass are the other GPU-particle fixes. Flames missing
  on a cold cache is a separate cause from the single pass's frozen torch.

## Evidence

- Porticus, Linux RADV with the pipeline cache off: 80 of 84 injection draws skipped. They showed the crypt torch
  without a flame (a dark smudge) before and with a flame after, in PR screenshots. Not tested on Windows.
- Ours: built on Windows, **not run in game, not verified** (impl-fork-ports.md status, 2026-11-05). Test plan R2:
  cold cache (rename `user\cache`, never the rest of `user\`), crypt start, `GOW3_CURVE_SYNC=0` then the default.
  (overturned 2026-11-12: T-UP1, PC, shader cache renamed away, both programs "ready synchronously"
  (docs/data/upstream-ports-t-up1.log), the torch flames back; verified by the user; History)

## History and pitfalls

- H11 / H13 (2026-11-17, HDR UI LUT): listing only the LUT's pixel program was not enough. The log said it was "ready
  synchronously", but its vertex stage (`0xf7457b588f171402`, with `0xf7457b588a024e47`) still went to the
  background and the draw was dropped (`GOW3_DROP_LOG`: `fs c401ca35ab81eb39, vs 0`); a RenderDoc capture showed the
  LUT all zero. With `sync_all` the three programs compile on the spot (3.3 / 0.4 / 0.3 ms), the builder draws into
  the LUT at boot, and the UI shows (the user: "confirmed, that fixed it").

- T-UP1 (2026-11-12, `upstream-ports`, PC, shader cache renamed away; log research/docs/data/upstream-ports-t-up1.log):
  both programs "ready synchronously" at 0.3 ms each; the user: the crypt torch has its flame, the main menu's
  torches have flames on the first start (before, only after returning to the menu), and the firefly that follows
  Dan has its trail of small stars again (missing in almost all earlier runs). Verified.

- spacepepperoni took it (`c758207`) and reverted it (`7f69812`, 2026-10-28) with no reason given. The inference
  is that it was one of an evening's reverts while they hunted stale GPU data, whose cause was their buffer path.
  The six runtime commits reverted with it were reapplied; this one was not.
- Risk: a level-load hitch of a few to tens of ms on a cold cache only. On the Deck every new build starts cold
  (inferred), so the Deck is where it matters.
- `GOW3_CURVE_SYNC` is not in `_facts/switches.tsv` (facts are taken from `deck-lab`), so it is named here and
  not in the switches field. (overturned 2026-11-12: `deck-lab` has it since `dd14bd3`; in switches.tsv now, and
  in the switches field since 2026-12-13)
- 2026-12-13: Interactions "Defaults: n/a ... because `lab` and `deck-lab` builds ... do not contain it" (with the
  cherry-pick note "Not tried" and "whether the bug shows there on a cold cache is unverified") and the front
  matter's `default_windows` / `default_deck` n/a corrected to on: `dd14bd3` on deck-lab since 2026-11-12, tag
  v2.3.0 (`git branch --contains`; vk_pipeline_cache.cpp `MustCompileSync` on gpu-profiling and deck-lab), and T-UP1
  showed the bug on a cold cache and the fix (Evidence).
