---
id: intel-arc-lds-barriers
kind: issue
title: "Intel Arc 130V: dark horizontal bands on Dan's body (issue #10)"
state: open
opened: 2026-11-30
updated: 2026-12-13
aliases:
  - "issue #10"
cards:
  - "[[lds-barriers-non64]]"
---
## Now (2026-12-13)

Fix built (ecc0b06: the barrier pass on for every GPU without 64-wide subgroups; card lds-barriers-non64), not in a
release yet. Open until it is tested on an Intel GPU (the user, 2026-12-13: no Intel device has tested it).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #10; the shadPS4 v0.18.1 progress report
  shows MediEvil's striped Dan before / clean after.

## Timeline

- 2026-11-30: cause found (the gate at vk_pipeline_cache.cpp:460), confirmed on the 4090 with `GOW3_LDS_BARRIERS=0`;
  fix built.
- 2026-12-01: upstream #5429 and #5285 not ported unless a report shows their symptoms (the user; card
  lds-barriers-non64).
- 2026-12-13 (the user): still open: no Intel device has tested it.
