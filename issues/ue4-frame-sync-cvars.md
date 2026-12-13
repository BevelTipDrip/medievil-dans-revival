---
id: ue4-frame-sync-cvars
kind: issue
title: "UE4 frame sync: r.GTSyncType=2 flip sync runs; r.GTSyncType=1 and r.OneFrameThreadLag=0 benchmarks"
state: in progress
order: 1
opened: 2026-12-03
updated: 2026-12-04
aliases:
  - r.GTSyncType
  - gtsync2-flip-sync
cards:
  - "[[flip-sync]]"
docs:
  - design-gtsync2-flip-sync.md
  - study-ue4-frame-sync-cvars.md
---
## Now (2026-12-04)

Flip sync (`GOW3_FLIP_SYNC`: UE4's r.GTSyncType=2 keyed to the frames the runtime shows, at the paced period instead
of a fixed 1/60 s) is fix built (2026-12-03 15:28, branch gtsync2-flip-sync, card flip-sync), not run; the design
calls it the vendor-neutral path to what Reflex does on NVIDIA. r.GTSyncType=1: the user saw no big difference, 0.1 %
lows in heavy views maybe higher; a benchmark is still listed, as is one of r.OneFrameThreadLag=0. All four frame-sync
settings run at engine defaults in this build (study-ue4-frame-sync-cvars.md).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Current order" item 1, remaining pacing work (2026-12-04).
- study-ue4-frame-sync-cvars.md (eboot, paks, the 4.21.2 source; run flip-trace-20261202-232436).
- Card flip-sync: flip-sync-test passes.

## Timeline

- 2026-12-03: study of r.OneFrameThreadLag, r.GTSyncType, rhi.SyncSlackMS and bSmoothFrameRate: all at engine
  defaults, none filters DeltaTime; UDP messaging never starts; GC every 61.1 s of game time (found).
- 2026-12-03: design of mode 2 above 60 Hz (design-gtsync2-flip-sync.md); fix built 15:28 (card flip-sync).
- 2026-12-04: the user's current order lists the flip sync runs and the r.GTSyncType=1 / r.OneFrameThreadLag=0
  benchmarks under the remaining pacing work.
