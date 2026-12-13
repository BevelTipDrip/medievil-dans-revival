---
id: gs-nan-position
title: Geometry shader vertices with a NaN position go outside the view volume (the map screen's fog wedge, "exploded vertex")
digest: "Reverted: a capture replay drew no wedge, so NaN geometry-shader vertices are harmless here; the map fog wedge is back since 2026-12-12, cause open"
area: ue4
status: reverted
platforms: all
default_windows: off
default_deck: off
origin: ours
class: C
commits:
  - "6190293"
files:
  - gpu/shadps4/shader_recompiler/backend/spirv/emit_spirv_special.cpp
symbols:
  - DropNanPosition
  - EmitEmitVertex
switches: []
tests: []
docs:
  - plan-gpu-profiling.md
related:
  - "[[pipeline-warmup]]"
checked:
---
## What it does

Before each `EmitVertex` of a geometry shader, a position with a NaN component is replaced by (0, 0, 0, -1): outside
the view volume on every side, so a primitive whose vertices are all NaN is rejected whole. AMD hardware discards
primitives with NaN vertices; Vulkan leaves them undefined, and NVIDIA rasterized some as long slivers.

The case (RenderDoc, `research-data/map-exploded-vertex-20261210/map_frame4570.rdc`, the map screen): UE4's
volumetric fog voxelization of a GPU particle emitter (eid 3847, `es_0x59e60dfe5201843d` / `gs_0xf9a54ecee1c50236` /
`fs_0x59e60dfe32c85d7f`, 96 indices x 17 instances, 16 particles each) into the 180x102x64 fog volumes. The last 22
particle slots had size 0 (dead or unused); the geometry shader scales by 1 / size (plain `V_RCP_F32`, no clamp or
legacy forms, so the PS4 computes the same NaN), every corner of those quads was NaN, and the slivers they drew
in a few slices became, after the fog integration, a pale wedge with hard edges across the left half of the screen
(the fog composite at eid 7086 brightened 2x there). Every other voxelize draw was clean. Seen "almost every time"
when going to the map quickly, rarely after a long wait on the menu (the user): a fresh emitter has dead slots.

## Invariants

- Geometry shaders only: 13 in the game (volumetric fog voxelization and light injection, the translucency
  lighting volume). Vertex shaders without a geometry stage are unchanged (no cost there); extend to
  `EmitEpilogue` only if a vertex shader case is found.
- A primitive with some NaN vertices is clipped, not discarded as on AMD (w = -1 moves that vertex outside every
  plane); w = 0 (a NaN replaced by zero) would have been worse: a vertex at infinity can stretch a mixed triangle
  across the screen.
- Cost: an IsNan, Any and Select per emitted vertex, branchless.
- Changes translated shaders: the translator fingerprint rebuilds the cache once.

## Interactions

- pipeline-warmup: the same geometry shader pipelines lost their vertex fetch data when warmed (the fog missing);
  that fix removed most exploded vertices; this one was aimed at the remaining fog wedge and did not remove it (run
  2026-12-11, Evidence).
- Not fixed here: the translator maps `V_MAC_LEGACY_F32` / `V_MAD_LEGACY_F32` to the plain multiply-add (0 x inf
  gives NaN where GCN gives 0; `V_MUL_LEGACY_F32` is handled). Not used by these shaders.

## History and pitfalls

- Present for months, "low priority" (the user); most of the map's exploded vertices went with the warmed fetch
  shader fix (pipeline-warmup, 2026-12-10); this wedge stayed, also with the warm-up off.
- Making the math NaN-free instead (a clamped reciprocal) was rejected: the PS4 computes the same NaN; only its
  rasterizer differs, and a translator change would touch every shader using the instruction.
- 2026-12-13: Interactions "[this fix removed] the remaining fog wedge" corrected to "aimed at it, did not remove
  it" (this card's Evidence: the run of 2026-12-11 with `6190293` still showed the wedge).

## Evidence

- Run 2026-12-11 00:1x (build 6190293, cache rebuilt): the wedge still showed on the map (the user). Then the user
  opened the capture: the replay has no wedge at all, while the port's F12 screenshot of the same frame has it. So
  the NaN particles, present in the replay, are harmless on this GPU, and the wedge comes from how the frame ran
  live (a race, or contents the replay resets). Reverted the same day (the user: no unnecessary code); next, a
  synchronization validation run.
- 2026-12-11: the wedge was the eboot patch "GPU particle fixed step in the single pass" (card
  particle-single-fixed, removed); it shows on about one frame in eight, which is why most captures missed it.
  (overturned 2026-12-12: the wedge returned with that patch absent from every run; it was one way to produce the
  wedge, the cause is open: particle-single-fixed History.)

- Found 2026-12-10 from the capture above (pixel history, the fog volume's writers, GS output per instance: NaN
  exactly on the size-0 particles). Fix built 2026-12-11 00:09 (6190293); run above.
