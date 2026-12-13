---
id: hdr-small-items
kind: issue
title: "Small HDR items (P12): Hilltop key order, WriteGameLut key, an HDR role byte, tonemapper loadOp"
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P12
cards:
  - "[[hdr-output]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-11-24)

Hilltop: key before the level-LUT lookup / pass break; the `WriteGameLut` key when ours declines; an HDR role byte
instead of four hash compares per draw; the tonemapper's loadOp DontCare when the rect covers the target. Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P12.

## Timeline

- 2026-11-24: listed by the performance deep dive.
