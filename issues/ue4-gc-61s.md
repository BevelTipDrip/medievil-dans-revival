---
id: ue4-gc-61s
kind: issue
title: "UE4 garbage collection every 61 s: bursts of ~5.5 ms frames in the Sleeping Village"
state: queued
order: 3
opened: 2026-12-12
updated: 2026-12-13
aliases:
  - gc.TimeBetweenPurgingPendingKillObjects
cards:
  - "[[frame-rows]]"
docs:
  - study-ue4-frame-sync-cvars.md
---
## Now (2026-12-13)

Queued 2026-12-12, "later if needed". Sleeping Village frame rows (runs 2026-12-12 04:55 and 05:20): bursts of 20-37
frames at ~5.5 ms (cap 4.17) at 124, 185 and 246 s in both runs; the GPU thread idle 3-5 ms a frame waiting for the
game's submits; draws and stage B normal. 61.1 s is UE4's gc.TimeBetweenPurgingPendingKillObjects default in this
eboot. Not yet observed directly: the WPR session village-check-20261212-045754.etl covers the 124.4 s burst (game
thread samples: GC or not; whether our page faults / locks inflate it). Then: a port-side cost, or the cvar (fewer
purges).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Current order" item 3 (2026-12-12).
- Frame rows `frame-stats-*.csv` of the 2026-12-12 04:55 and 05:20 runs; WPR village-check-20261212-045754.etl.

## Timeline

- 2026-12-03: GC runs every 61.1 s of game time (study-ue4-frame-sync-cvars.md; found, static).
- 2026-12-12 04:55 / 05:20: frame rows show the bursts at 124, 185 and 246 s in both runs (found).
- 2026-12-12: queued as item 3, later if needed (in the queue doc 2026-12-13).
