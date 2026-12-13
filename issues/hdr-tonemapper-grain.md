---
id: hdr-tonemapper-grain
kind: issue
title: "HDR: drop the tonemapper grain (8-bit dither on 10-bit PQ)"
state: open
opened: 2026-11-21
updated: 2026-11-22
aliases: []
cards:
  - "[[hdr-output]]"
docs:
  - study-hdr.md
  - plan-hdr-final.md
---
## Now (2026-11-22)

Idea (2026-11-21): `r.Tonemapper.GrainQuantization`'s 8-bit dither lands on 10-bit PQ as ~+-2 codes; patch it out in
the recompiler pass as its own run (H38). The x100 pass it was to share is not carried into plan-hdr-final (our own
tonemapper pass instead; the map screen's variant keeps film grain, no dither); the plan's step 6 still lists "grain /
FXAA luma".

## Evidence

- Work queue row (history): "HDR: drop the tonemapper grain in HDR".

## Timeline

- 2026-11-21: idea (H38).
- 2026-11-22: plan-hdr-final step 6 lists grain / FXAA luma for later.
