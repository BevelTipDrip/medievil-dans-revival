---
id: ue4-override-presets
kind: issue
title: "ue4_override.py High / Ultra presets: shadow values overwritten by the shadow tables"
state: open
opened: 2026-10-30
updated: 2026-10-30
aliases: []
cards:
  - "[[graphics-quality-sync]]"
  - "[[live-graphics-options]]"
docs:
  - study-live-switches.md
---
## Now (2026-10-30)

`r.Shadow.MaxResolution`, `r.Shadow.DistanceScale` and `r.Shadow.CSM.MaxCascades` from the High / Ultra presets are
overwritten later by the local / sun shadow tables (study-live-switches.md): the presets do not do what they say. The
row was not updated; card graphics-quality-sync (quality and its 18 settings in sync) and live-graphics-options
("Preset removed") came later, so this may be moot: not recorded.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "ue4_override.py High/Ultra" row.

## Timeline

- 2026-10-30: found (study-live-switches.md).
