---
id: sharpness-setting
kind: issue
title: Sharpness setting to offset TAA softness (instead of AMD CAS)
state: open
opened: 2026-11-21
updated: 2026-11-21
aliases: []
cards:
  - "[[ue4-cvars-tool]]"
docs:
  - study-hdr.md
---
## Now (2026-11-21)

Idea (the user, 2026-11-21): a sharpness setting to offset TAA softness instead of AMD CAS. The tonemapper has no
sharpen path compiled in (H38); leads: `r.TemporalAACatmullRom`, `r.TemporalAAFilterSize`,
`r.TemporalAACurrentFrameWeight` (in the eboot), boot tests through `GOW3_UE4_CVARS`. Not started; plan-hdr-final.md
lists "sharpness" among the later decisions.

## Evidence

- Work queue row (history): "Sharpness setting".

## Timeline

- 2026-11-21: idea (the user).
