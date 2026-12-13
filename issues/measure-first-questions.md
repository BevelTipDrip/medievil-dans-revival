---
id: measure-first-questions
kind: issue
title: "Measure-first questions (P16): flip mode, pool churn, region lock, DMA draws, IsDisplayBuffer growth"
state: open
opened: 2026-11-24
updated: 2026-12-04
aliases:
  - P16
cards:
  - "[[host-map-stats]]"
  - "[[display-trace]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-12-04)

Questions to measure before any change: independent flip or composed (PresentMon) in SDR / HDR; pool decommit /
recommit churn (`GOW3_HOST_MAP_STATS`, dev build since P5); the region lock held across uploads; the DMA-draw rate
(fault buffer); `IsDisplayBuffer` list growth past 16. The readback question (which tiny linear readbacks the CPU ever
reads) moved to the transfer audit (2026-12-04).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P16.

## Timeline

- 2026-11-24: listed by the performance deep dive.
- 2026-12-04: the readback counter planned in the transfer audit (the user's current order, item 2).
