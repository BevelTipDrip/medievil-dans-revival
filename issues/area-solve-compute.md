---
id: area-solve-compute
kind: issue
title: HDR area solve as a parallel compute shader (P11)
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P11
cards:
  - "[[hdr-output]]"
docs:
  - study-perf-deepdive-20261123.md
  - plan-hdr-final.md
---
## Now (2026-11-24)

40 serial GradeScene + Newton steps in one fragment (~50-200 us per rebuild); matters only if blend-volume levels
rebuild often: check Inside the Asylum, Lake, Haunted Ruins. Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P11.

## Timeline

- 2026-11-24: listed by the performance deep dive.
