---
id: shadow-occlusion-queries
kind: issue
title: Real results for the ~20 remaining shadow occlusion queries
state: open
priority: low
opened: 2026-10-30
updated: 2026-10-30
aliases:
  - pending fix 12
cards:
  - "[[O2-O3]]"
  - "[[hzb-remap]]"
docs:
  - study-frame-cost-2026-10-29.md
---
## Now (2026-10-30)

Expected -1 % to +3 %. The study's costs: O2 opens a query segment on all ~270 passes, adds a submit a frame and a
blocking tail when results are late (risk to the 0.1 % lows). Step 0 offline: the RenderDoc depth-test overlay for the
19 boxes in heavy_frame41595.rdc; stop if <= 2 are hidden. Card O2-O3 (real occlusion results) is superseded: dropped
because the game's render thread waits on results. Low priority.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Pending fixes (research 2026-10-29)" item 12.

## Timeline

- 2026-10-19: O2 / O3 runs (card O2-O3): correct, but the result wait costs more; dropped.
- 2026-10-29: ranked by the frame-cost study (item 12).
- 2026-10-30: open, low.
