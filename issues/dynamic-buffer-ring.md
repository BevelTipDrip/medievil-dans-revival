---
id: dynamic-buffer-ring
kind: issue
title: "Dynamic read-only buffers over 16 KB through the arena: a pass end per upload (P9)"
state: in progress
order: 2
opened: 2026-11-24
updated: 2026-12-04
aliases:
  - P9
cards:
  - "[[S2]]"
  - "[[perf-diag]]"
  - "[[effects-resolution]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-12-04)

Each such upload ends the render pass and adds a transfer barrier: 4-8.6 extra pass ends a frame; candidate fix a
stream-ring path. Measure first (`GOW3_PERF_DIAG`, `GOW3_BUFFER_STATS`); the diagnostic run was set up 2026-11-24
(state "measuring"). The user: spark-heavy hits drop the GPU clock 150-200 MHz at 98-99 % usage, and pass breaks
reload 4K targets. In the same fights P17's profile saw arena uploads / pass breaks per frame barely change (the spark
cost is not a transfer cost). Part of the transfer audit.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P9 and P17.

## Timeline

- 2026-11-24: listed; the diagnostic run set up (measuring).
- 2026-11-24: P17's GPU profile in the spark fights: arena uploads / pass breaks per frame barely change (found).
- 2026-12-04: taken into the transfer audit (the user's current order, item 2).
