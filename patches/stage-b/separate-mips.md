---
id: separate-mips
title: "A target sampled only in other mips is not a feedback loop (UE4's HZB build): one barrier batch a mip instead of two"
digest: The plain path needs every read of the image in the draw to pass the separate-mips test; another bind path, mip overlap or layer split keeps the feedback loop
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
  - gpu/shadps4/video_core/texture_cache/image.h
symbols:
  - MipMask
  - SeparateMips
  - target_mips
  - sampled_separate
  - sampled_overlap
switches:
  - GOW3_SEPARATE_MIPS
tests: []
docs:
  - plan-gpu-profiling.md
related:
  - "[[perf-diag]]"
checked:
---
## What it does

UE4's HZB build (2048x1024 R16F, 11 mips at the Graveyard) draws mip k while sampling mip k-1 of the same image
through a one-mip view (RenderDoc, map capture 2026-12-10: eids 1654-1771, `view mips (k-1)+1`, target mip k). The
port treated every image that is both a target and a texture in a draw as a feedback loop: the whole image in
`AttachmentFeedbackLoopOptimalEXT`, a flush of the texture's barrier at the pass start (`BeginRenderingFull`) and a
second batch at the draw: two whole-image batches per mip, 19 a frame (perf-diag, Graveyard 2026-12-11).

Now each draw records the mips it renders to (`binding.target_mips`, set where targets are marked) and, in the
texture transitions, whether the image is sampled only in other mips (`sampled_separate`) or also in the target mips
or an unknown range (`sampled_overlap`). Sampled only in other mips: the sampled mips go to ShaderReadOnly and the
target mips to ColorAttachment, both per subresource, in the draw's one barrier batch; no feedback loop dynamic
state. Otherwise as before. `GOW3_SEPARATE_MIPS=0`: as before.

## Invariants

- The plain path is taken only when every texture read of the image in the draw went through the separate test
  (`sampled_separate` set, `sampled_overlap` not): an image bound by another path keeps the feedback loop.
- Mip masks are 14 bits; a range past mip 13 counts as all mips (overlap).
- Per-mip states (`subresource_states`) for that image: later whole-image transitions emit one barrier per mip in the
  same batch (GetBarriers' partial path), not more batches.
- Layers are not compared: a draw rendering to one layer and sampling another of the same mip stays a feedback loop.
- Depth targets and storage (force_general) bindings are unchanged.

## Interactions

- perf-diag: the counts this was judged by ("Barrier: ... [2048x1024 R16Sfloat] AttachmentFeedbackLoopOptimalEXT").
- HZB occlusion (perf_hzb_occlusion, hzb-remap) reads the result: a wrong HZB shows as objects popping in or out.

## History and pitfalls

- 2026-12-11: from the barrier list after the stencil clear; the HZB chain was the second-largest group.

## Evidence

- Fix built 2026-12-11 15:32 (aafb01e), run 2026-12-11 (dev, perf-diag, `perfdiag-graveyard-5.log`): the HZB image's
  barrier batches 11 a frame (19 before: the per-mip pair now one batch); the user: no pop-in or missing objects, quick
  camera turns in corridors included. A validation run on the image is still to do.
