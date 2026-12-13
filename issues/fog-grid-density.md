---
id: fog-grid-density
kind: issue
title: Volumetric fog grid at PS4 density for 4K (GridPixelSize 16 -> 32)
state: open
opened: 2026-10-30
updated: 2026-10-30
aliases:
  - pending fix 7
cards: []
docs:
  - study-frame-cost-2026-10-29.md
  - study-fog.md
---
## Now (2026-10-30)

Expected GPU 0.05-0.2 ms a frame, more on weak GPUs; a candidate quality option (graphics settings). The study's open
conflict: a device-profile cvar may outrank `[SystemSettings]`; its zero-launch first step reads the fog dispatch
durations in existing traces (park it under 0.15 ms). The UE4 cvar list (2026-11-21) notes the fog grid is set by the
PS4 device profile, so a live row rather than the boot pak. Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Pending fixes (research 2026-10-29)" item 7; "Found on the way",
  UE4 cvar candidates.

## Timeline

- 2026-10-29: ranked by the frame-cost study (item 7).
- 2026-11-21: the framedsc cvar list: the fog grid is set by the PS4 device profile (a live row, not the boot pak).
