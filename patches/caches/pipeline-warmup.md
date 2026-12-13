---
id: pipeline-warmup
title: Shader cache warm-up at start with pipeline binaries (GOW3_PIPELINE_WARMUP), a translator fingerprint that rebuilds a stale cache, and the warmed pipelines' fetch shader
digest: Translator fingerprint must cover all translation code, else a stale shader cache is reused (missing fog); warmed pipelines fetch from the fetch-shader stage.
area: caches
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits: []
files:
  - gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_pipeline_serialization.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_pipeline_cache.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_pipeline_cache.h
  - gpu/cmake/TranslatorHash.cmake
  - gpu/CMakeLists.txt
  - launcher/medievil_launcher.py
  - tests/test_launcher_controls.py
symbols:
  - UseOnDemandPipelines
  - StartBackgroundWarmUp
  - WarmUp
  - CheckCacheProfile
  - SaveTranslatorHash
  - TranslatorHashMatches
  - GOW3_TRANSLATOR_HASH
  - LoadShaderMeta
  - PumpWarmUp
  - LoadGraphicsPipeline
  - WarmVerify
  - VerifyWarmStage
  - VerifyWarmPipeline
switches:
  - GOW3_PIPELINE_WARMUP
  - GOW3_WARMUP_VERIFY
tests:
  - test_launcher_controls
docs:
  - plan-gpu-profiling.md
related: []
checked:
---
## What it does

- **Warm-up**: the shader cache (translated SPIR-V and shader metadata by the game's shader hash, plus the pipeline
  keys) is loaded at start, in the background while the game runs (`StartBackgroundWarmUp`, a corner note) or on a
  loading screen (`WarmUp`, with `GOW3_BACKGROUND_WARMUP=0`, launcher "Load shader cache in the background" unticked).
  Since the upstream merge of 2026-10-20 (`d31e360`, "load pipelines on demand to preserve the FPS") the presenter
  skipped it whenever the driver had pipeline binaries (`UseOnDemandPipelines`), so every shader was translated at
  its first use in each session: the post-load stalls (plan-gpu-profiling.md: stage A waiting ~7 ms per shader in
  `Shader::TranslateProgram`, the GPU starved). `GOW3_PIPELINE_WARMUP` (default on; `0` the on-demand start; launcher
  "Prepare saved shaders at start", app setting `pipeline_warmup`) runs it with the binaries kept.
- **Translator fingerprint**: `gpu/cmake/TranslatorHash.cmake` hashes the shader recompiler's sources and the pipeline
  cache code that specialises shaders and writes the cache, at build time (`GOW3_TRANSLATOR_HASH`, a generated header
  rewritten only when the value changes). `CheckCacheProfile` stores it in the cache (`ShaderProfile` "translator")
  and rebuilds the cache once when it is missing or differs ("Shader cache: written by another shader translator
  build: rebuilding it"). The driver's pipeline binaries need no such check: the driver keys them over the whole
  create info, shader modules included.

- **Fetch shader of warmed pipelines**: a pipeline takes its vertex fetch data (vertex layout, vertex and instance
  offset registers) from the stage that has a fetch shader, as `RefreshGraphicsStages` does. The warm-up took the
  last stage's: in pipelines with a geometry stage (SwStage order Fragment, TCS, TES, Vertex, Geometry) that was the
  geometry stage's, none, so the warmed pipeline drew without vertex layout or offsets.
- **Check (dev builds)**: `GOW3_WARMUP_VERIFY=1` translates each warmed shader permutation again at its first use and
  compares SPIR-V, the kept Info, the SRT walker and the specialization; each warmed graphics pipeline at its first
  use against the live draw (fetch shader, samples, sample shading, rect/quad tessellation shaders, clip-distance
  shader, vertex inputs without dynamic vertex input). Lines `Warm-up verify: ...`; differing SPIR-V in
  user/shader/warm-verify. Slow (a translation per warmed permutation on the GPU thread): diagnostic runs only;
  draw-preparation workers are bypassed while on. Release builds compile it out.

## Invariants

- The fingerprint covers `shadps4/shader_recompiler/**` and vk_pipeline_cache.cpp/.h and
  vk_pipeline_serialization.cpp: a change there means one session of first-use translation for every player after
  an update (the cache rebuilds), none otherwise. Translation code elsewhere would need adding to the list.
- An unchanged tree does not rebuild (checked 2026-12-09: "ninja: no work to do").
- The cache restores only part of each shader's `Info` (InfoPersistent, user data, SRT); the rest stays default for
  warmed shaders. Not seen to matter with a fresh cache (fog, the map: the user, 2026-12-09); the field-by-field
  check (cached vs fresh translation) is the tool if it ever does.

## Interactions

- The launcher's shader options: "Use pipeline binary cache" (kept: the warm-up restores pipelines from the binaries),
  "Load shader cache in the background" (background warm-up or loading screen), "Fast shader cache loading
  (parallel)" (loading screen only), "Compile new shaders in the background" (shaders not in the cache).
- RenderDoc hides the pipeline binaries: the warm-up then builds pipelines itself, as before.

## History and pitfalls

- 2026-12-08: the warm-up turned on (`GOW3_PIPELINE_WARMUP=1`, build 23:26): the post-load blips gone (the user), 1,081
  of 1,121 cached pipelines in 1.73 s in the background (6 threads). But volumetric fog was missing (the map's locked
  areas, Dan's crypt darker), persisting across reloads and with the loading-screen variant. Clearing the shader cache
  fixed it: the cache held translations from older builds, never used while every session translated on demand, and
  the warm-up reused them. Hence the fingerprint. (Upstream's note that the warm-up "drew levels black with red
  outlines" (1.3.8, 29 Oct) and our 2026-11-14/15 incidents, all RenderDoc runs, may be the same stale-cache effect.)
- 2026-12-09: on by default (the user), with the launcher checkbox.
- 2026-12-09: the fog broke again on the second launch of the fingerprint build (the first, rebuilding, was fine): a
  cache written by the same build. So not (only) a stale cache. Ruled out by reading: Info fields the cache does not
  keep (unused after translation), SRT walkers (position-independent; no patched-walker lines), session addresses
  (motion vertex shaders already refused), shader patches (none, compiled off), the permutation key. Found: the
  warmed pipelines' fetch shader came from the last stage; the game has 13 geometry shaders (UE4 draws volume
  slices with them: volumetric fog voxelization and light injection, the translucency lighting volume). Which
  pipeline a session used depended on a race: the first one ready for a key wins (`PublishFirst`), the game's own
  when it drew the fog before the warm-up (about 1.2 s) got there; hence the good warmed session at 00:02. Also
  fits the "exploded vertex" seen on the map screen consistently for a few days (the user, 2026-12-10). Both warm-up
  paths took the stage order; the blocking load could also carry a failed pipeline's stages into the next.

- 2026-12-10 (the user): one "exploded vertex" (a stretched object or effect) remains on the map screen,
  months old, also with the warm-up off, almost every time; it often stays away after a long wait on the menu. Not
  this patch. Candidate: a once-only draw skipped while its pipeline compiles in the background (as the particle
  curve injection and the HDR UI LUT, `MustCompileSync`). Tests: "Compile new shaders in the background" off (gone
  = a skipped draw), then a dev launch with `GOW3_DROP_LOG=1` for the program pairs skipped on the way into the map.
  (overturned 2026-12-11: the wedge was the eboot patch "GPU particle fixed step in the single pass" (the user: five
  launches without it, never; with it, at once), removed in `07038ba` (particle-single-fixed), not a skipped draw.
  The wedge returned 2026-12-12 without that patch, cause open: particle-single-fixed History)

## Evidence

- Fetch-shader fix built 2026-12-10 21:58 (`7fe332b`), run 2026-12-10: one rebuilding launch, then three warmed
  (two release, one dev with `GOW3_WARMUP_VERIFY=1`): the fog loaded every time (the user). The dev run checked 470
  warmed shader permutations and 42 warmed pipelines: SPIR-V, specialization, SRT walkers, Info fields, fetch
  shaders and pipeline state all the same as a fresh build. (It flagged 307 for resource-list bytes that were all
  padding: the check compares field by field since, rebuilt 22:23.)

- Fix built 2026-12-09 00:27 (release and dev, translator `0xe6086f7cb86b7270`); launcher tests pass. Not run yet with
  the fingerprint: the first start rebuilds the cache (no "translator" entry yet), the second should warm up from it
  with no post-load blips and correct fog. (overturned 2026-12-09: run; the rebuilding start was fine, the second
  launch lost the fog again: History 2026-12-09; the cause was the warmed pipelines' fetch shader, its fix's run is
  the entry above)
