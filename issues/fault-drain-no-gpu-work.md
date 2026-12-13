---
id: fault-drain-no-gpu-work
kind: issue
title: Guest faults that need no GPU work drain the draw pipe (P8)
state: open
order: 2
opened: 2026-11-24
updated: 2026-12-04
aliases:
  - P8
cards:
  - "[[gpu-write-twins]]"
  - "[[fault-page-download]]"
  - "[[D1]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-12-04)

The twin / finished-page / no-GPU-bytes / unmap-discard branches of `InvalidateRegion` go through stage A with a full
drain: ~0.3-1 ms on a guest thread, up to ~70-100 a second in heavy scenes (inferred, not measured). Proposal: inline
them. Medium risk (locking). Part of the transfer audit (item 2). Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P8.

## Timeline

- 2026-11-24: listed by the performance deep dive (inferred cost).
- 2026-12-04: taken into the transfer audit (the user's current order, item 2).
