---
id: eager-reads
title: Images a draw inside a pass reads are made readable at the pass switch after their write (no pass ended and reopened for the barrier)
digest: "Fix built, not run: transitions fire only at a target switch, never ending a continuing pass; flag only reads in draws continuing the open pass"
area: stage-b
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: C
commits: []
files:
  - gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.h
  - gpu/shadps4/video_core/texture_cache/image.h
  - gpu/shadps4/video_core/texture_cache/texture_cache.h
symbols:
  - EagerReads
  - NoteEagerWrite
  - UpdateEagerReads
  - DrawTargets
  - ContinuesOpenPass
  - eager_draw_targets
  - eager_pending
  - eager_last_targets
  - eager_read
  - IsLive
switches:
  - GOW3_EAGER_READS
tests: []
docs:
  - plan-gpu-profiling.md
related:
  - "[[perf-diag]]"
  - "[[separate-mips]]"
checked:
---
## What it does

The port transitions a texture to readable when a draw binds it. When that draw is inside an open render pass
whose targets it keeps, the barrier ends the pass and the same targets are opened again ("Pass reopened on the same
targets", perf-diag): ~4 a frame at the Graveyard (2026-12-11: an 894x52 RGBA8 target, the 180x102 fog volume after
its compute pass, 1024x1024 RGBA32F targets, the 400x400 cleared image).

Such an image gets a persistent `eager_read` flag the first time its read transition happens in a draw that
continues the open pass (its targets, `DrawTargets`, equal the open pass's: `ContinuesOpenPass`; GPU thread binds
only). When a flagged colour image is written again (a render target of a draw, a storage image, a
fast-clear eliminate or recognised compute clear), its id and uid go on `eager_pending` (at most 64). At the next
`BeginRenderingFull` whose targets differ from the previous one's (the old pass ends there anyway), every pending
image the new pass does not render to is transitioned to ShaderReadOnly (pre-rasterization + fragment stages) in
that draw's barrier batch, unless it is already readable (no barrier then). The draw that reads it later finds it
ready. `GOW3_EAGER_READS=0`: as before.

## Invariants

- Only a switch of targets triggers the transitions, so they never end a pass that continues.
- Pending entries are checked with `TextureCache::IsLive(id, uid)` (freed or reused slots are dropped).
- Depth images are never flagged (their read-only layouts are handled elsewhere).
- Marks and storage writes come only from the GPU thread (`!on_helper`): the binding helper runs while buffer
  binding can end the pass.
- A flagged image written and then used other than as a sampled texture costs an extra transition, always between
  passes.

## Interactions

- separate-mips: the HZB's mips are tracked per subresource; an eager transition of a whole image covers all mips.
- perf-diag: judged by "Pass reopened on the same targets after vk_rasterizer.cpp:1465 -> ..." lines.

## History and pitfalls

- 2026-12-11: from the reopen report with end details (perf-diag f9a208e).

## Evidence

- First build (28283cd), run 2026-12-11 (`perfdiag-graveyard-6.log`): the barrier-caused reopens were gone (only the
  64x64 dispatch in mid-pass left), but barrier batches went 105 -> 256 a frame and pass switches 128 -> 14: the
  flag was set for any read with a pass open, which includes every draw starting a new pass, so most targets were
  flagged and every pass switch carried a batch; and readable images got ShaderReadOnly > ShaderReadOnly barriers for
  a stage. Fixed the same day (the flag only for draws continuing the pass; readable images skipped).

- Fix built 2026-12-11 16:16: not run yet. To check: the barrier-caused reopens (~4 a frame) gone or fewer, no new
  ones, no visual change.
