---
id: hdr-pipeline-precreate
kind: issue
title: HDR pipelines created synchronously at first use (P7)
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P7
cards:
  - "[[hdr-output]]"
  - "[[particle-curve-sync-compile]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-11-24)

HDR pipelines are created synchronously at first use: the first HDR frame, the first Hilltop, the first blur menu; the
overlay's HDR pipeline per UI-brightness value. Proposal: pre-create them when HDR turns on. Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P7.

## Timeline

- 2026-11-24: listed by the performance deep dive.
