---
id: disjoint-uploads
title: No barrier between UE4's HZB occlusion bound uploads that write disjoint blocks of the same texture
digest: "Fix built, not run: only the HZB rect-copy shader's disjoint blocks skip the barrier; blocks come from its ring constants, any other write resets tracking"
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
symbols:
  - DisjointUpload
  - RectUploadShader
  - upload_rects
  - num_upload_rects
  - UploadRect
switches:
  - GOW3_DISJOINT_UPLOADS
tests: []
docs:
  - plan-gpu-profiling.md
related:
  - "[[hzb-remap]]"
  - "[[perf-diag]]"
  - "[[eager-reads]]"
checked:
---
## What it does

UE4's `FHZBOcclusionTester` (used: hzb-remap turns it on and serves its results) puts the bounds of the primitives it
tests into two 256x256 RGBA32UI textures (centres and extents, floats), one 8x8 block per dispatch of the game's
rectangle-copy compute shader `0x8a80b0c16b52099b` (texel cb[4]+x, cb[5]+y for x < cb[6], y < cb[7]; it never reads
the texture), alternating between the two textures; one full-screen draw then tests every box against the HZB into a
256x256 RGBA8 result read back for the CPU (RenderDoc, map capture 2026-12-10: eids 1777-1812 the uploads, 1824 the
test). The port put a write-after-write barrier before every upload (~13 a frame at the Graveyard, perf-diag
2026-12-11). Blocks that do not overlap need none: the test draw's own barrier waits for all of them.

`DisjointUpload` (the storage binding of a compute dispatch): for this shader only, the block from the constant ring
copy of its constants (none in the ring: no skip); the barrier is skipped when the image's last access was this
shader's write since its last barrier (tracked blocks, image state General / compute / shader write, no per-mip
states) and the new block overlaps none of the tracked ones (at most 16). Otherwise the barrier as before, and the
tracking restarts with this block. `GOW3_DISJOINT_UPLOADS=0`: as before.

## Invariants

- Any other storage write of the image (another shader, the force_general / target path, a helper-thread bind)
  resets the tracking; a read or a render-target or transfer write changes the image's state, which ends it too.
- The block must come from the ring (the dispatch's own constants), never guest memory at record time (it may hold
  a later dispatch's).
- Sanity: a block of zero size or larger than the image is not taken.

## Interactions

- hzb-remap: reads the test's results; a wrong bound would show as wrong culling (popping).
- eager-reads: the textures may be flagged; their transitions are unaffected.

## History and pitfalls

- 2026-12-11: found through perf-diag's shader names on dispatch barriers, the shader read from its SPIR-V, the
  textures' contents decoded from the capture.

## Evidence

- Fix built 2026-12-11 17:23: not run yet. To check: the 256x256 RGBA32UI General>General barriers (13.6 a frame) mostly
  gone; no popping (occlusion).
