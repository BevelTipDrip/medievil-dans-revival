---
id: intel-arc-lds-barriers
kind: issue
title: "Intel Arc 130V: dark horizontal bands on Dan's body (issue #10)"
state: in progress
opened: 2026-11-30
updated: 2026-12-01
aliases:
  - "issue #10"
cards:
  - "[[lds-barriers-non64]]"
---
## Now (2026-12-01)

Cause confirmed (the user, 2026-11-30: `GOW3_LDS_BARRIERS=0` on the 4090 brought the same bands): upstream shadPS4
#4941's barrier pass for compute shaders built for one 64-thread wave ran only on NVIDIA / KosmicKrisp, so GPUs
narrower than 64 (Intel Arc: 32) raced. Fix built: the pass on for every GPU without 64-wide subgroups (card
lds-barriers-non64). To confirm with the reporter. The code commit (ecc0b06) is on the gpu-profiling line, not in a
release tag (git, 2026-12-13). Upstream #5429 / #5285 are not ported: not needed for MediEvil unless a report shows
them (the user, 2026-12-01).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #10; the shadPS4 v0.18.1 progress report
  shows MediEvil's striped Dan before / clean after.

## Timeline

- 2026-11-30: cause found (the gate at vk_pipeline_cache.cpp:460), confirmed on the 4090 with `GOW3_LDS_BARRIERS=0`;
  fix built.
- 2026-12-01: upstream #5429 and #5285 not ported unless a report shows their symptoms (the user; card
  lds-barriers-non64).
