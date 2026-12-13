---
id: low-end-scaling
kind: issue
title: "Scaling on lower-end hardware: raw costs here, then fewer cores / threads and a slower GPU"
state: open
opened: 2026-10-30
updated: 2026-10-30
aliases:
  - order 2026-10-30 item 6
cards: []
---
## Now (2026-10-30)

Measure raw costs on this system, then emulate fewer cores / threads and a slower GPU, and look for non-linear drops
(the CPU / GPU pipeline is asynchronous; a bottleneck on one side may behave badly). The planned study-scaling.md was
never written. Not started.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's order (2026-10-30)" item 6.

## Timeline

- 2026-10-30: listed (the user's order).
