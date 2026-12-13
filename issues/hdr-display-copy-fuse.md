---
id: hdr-display-copy-fuse
kind: issue
title: "The game's HDR display-buffer copy and a separate tonemapper / UI composite: fuse them (P10)"
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P10
cards:
  - "[[hdr-output]]"
docs:
  - study-perf-deepdive-20261123.md
  - plan-hdr-final.md
---
## Now (2026-11-24)

~0.1-0.25 ms a frame (inferred): our tonemapper could write the scene texture directly, or one fused pass. A RenderDoc
study first: event 1058 of hdr-final-step2-20261122/menu_frame11835.rdc and the readers in between. Not started.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P10.

## Timeline

- 2026-11-24: listed by the performance deep dive.
