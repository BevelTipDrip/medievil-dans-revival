---
id: memory-small-items
kind: issue
title: "Smaller memory items (P14): copy-thread guest reads, grade blocks, staging trim, IsMapped"
state: open
order: 2
opened: 2026-11-24
updated: 2026-12-04
aliases:
  - P14
cards:
  - "[[deferred-copy-backing]]"
  - "[[copy-thread-backing-view]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-12-04)

Four items, none built: (a) the copy thread's `CopySparseMemory` reads the guest mapping (read the backing view
instead: the stall / deadlock class); (b) grade / tonemapper blocks read from the stage-A ring copy (LANDMINES 29);
(c) staging idle trim by time (3000 frames = ~13 s at 237 FPS); (d) the warning-only `IsMapped` (recursive lock +
allocation) in `UpdatePageWatchers`. Part of the transfer audit (item 2).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P14.

## Timeline

- 2026-11-24: listed by the performance deep dive.
- 2026-12-04: taken into the transfer audit (the user's current order, item 2).
