---
id: pipeline-warmup
title: Shader cache warm-up at start with pipeline binaries (GOW3_PIPELINE_WARMUP), and a translator fingerprint that rebuilds a stale cache
area: caches
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
files: gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp, gpu/shadps4/video_core/renderer_vulkan/vk_pipeline_serialization.cpp, gpu/cmake/TranslatorHash.cmake, gpu/CMakeLists.txt, launcher/medievil_launcher.py, tests/test_launcher_controls.py
symbols: UseOnDemandPipelines, StartBackgroundWarmUp, WarmUp, CheckCacheProfile, SaveTranslatorHash, TranslatorHashMatches, GOW3_TRANSLATOR_HASH
switches: GOW3_PIPELINE_WARMUP
tests: test_launcher_controls
docs: plan-gpu-profiling.md
related:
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

## Evidence

- Fix built 2026-12-09 00:27 (release and dev, translator `0xe6086f7cb86b7270`); launcher tests pass. Not run yet with
  the fingerprint: the first start rebuilds the cache (no "translator" entry yet), the second should warm up from it
  with no post-load blips and correct fog.
