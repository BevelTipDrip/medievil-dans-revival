---
id: map-fog-wedge
kind: issue
title: "Map screen: a pale fog wedge with hard edges (\"exploded vertex\"), cause open"
state: open
opened: 2026-11-21
updated: 2026-12-17
aliases:
  - exploded vertex
  - fog wedge
  - flickering transparent exploded vector
cards:
  - "[[pipeline-warmup]]"
  - "[[gs-nan-position]]"
  - "[[particle-single-fixed]]"
  - "[[single-particle-pass]]"
  - "[[particle-flip-guard]]"
docs:
  - plan-gpu-profiling.md
---
## Now (2026-12-13)

The map screen shows a pale fog wedge with hard diagonal edges over part of the screen: UE4's volumetric fog
voxelization of the map's cloud particles. Intermittent: about one frame in eight (with the particle patch on,
2026-12-11), "almost every time" going to the map quickly, rarely after a long wait on the menu; present for months,
"low priority" (the user). Cause open: it returned on 2026-12-12 with the "GPU particle fixed step in the single pass"
patch absent, so that patch was one way to produce it, not the only one. The 2026-12-13 test with the patch put back
did not apply it. The jitter regression (graveyard-static-jitter) appeared at the same time.

## Ruled out

- Warmed pipelines without the vertex fetch shader as the remaining cause: that fix (7fe332b, 2026-12-10) removed most
  exploded vertices; the wedge stayed, also with the warm-up off.
- NaN geometry-shader vertices on this GPU: the capture's replay draws no wedge while the port's F12 screenshot of the
  same frame has it; the NaN guard (6190293) did not stop it; reverted (7af179c).
- The particle fixed-step patch as the only cause: removed 2026-12-11 (07038ba); the wedge came back 2026-12-12
  without it.

The user, 2026-12-17: rarer since the particle fixed-step patch was removed (2026-12-11), but not fixed; to be
tackled later. Not to be listed as fixed in release notes.

## Evidence

- RenderDoc research-data/hdr-map-20261121/x100off_frame21943.rdc (2026-11-21, the queue row's capture);
  research-data/map-exploded-vertex-20261210/map_frame4570.rdc (voxelize eid 3847, fog composite eid 7086).
- Reference image of the look (queue row):
  `C:\Users\Ty\MGS4-SSAA-AspectRatio-Enabler\Hud Examples\109-1728444930-161149383.png`.
- Cards: pipeline-warmup (History 2026-12-09 / 10), gs-nan-position (Evidence), particle-single-fixed (History
  2026-12-11 / 12 / 13); plan-gpu-profiling.md ("Warm-up re-enabled").
- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Map screen: Flickering transparent exploded
  vector" (state "captured").

## Timeline

- 2026-11-21: "Flickering transparent exploded vector" on the map screen (the user; intermittent), caught in RenderDoc
  (x100off_frame21943.rdc, HDR, `GOW3_HDR_LUT_X100=0`).
- 2026-12-09: warmed pipelines took the fetch shader of their last stage; the 13 geometry-shader pipelines (fog
  voxelization, light injection, translucency lighting volume) drew without vertex layout; fits the "exploded vertex"
  the user saw on the map for a few days (found; card pipeline-warmup).
- 2026-12-10: map_frame4570.rdc: the wedge traced to the fog voxelization of a GPU particle emitter whose size-0
  particles give NaN geometry-shader vertices, drawn as slivers (found; card gs-nan-position).
- 2026-12-10 21:58: fetch-shader fix built (7fe332b), run: fog right on every start; most exploded vertices gone, the
  wedge stayed, also with the warm-up off.
- 2026-12-11 00:09: NaN-position guard fix built (6190293); run 00:1x: the wedge still showed; the replay has none;
  reverted the same day (7af179c).
- 2026-12-11 02:49: the "GPU particle fixed step in the single pass" eboot patch removed (07038ba): the user, five
  launches without it, never; on again, at once (card particle-single-fixed).
- 2026-12-12: the wedge is back without the patch (release exe built 2026-12-11 22:27, faa5eb8 plus uncommitted dev
  tooling; `perf_particle_single_pass=1`): not only this patch (found).
- 2026-12-13: a test with the patch put back (a working-tree revert of 07038ba) did not apply it (57 patch writes: the
  launcher's saved selection lacked it).
