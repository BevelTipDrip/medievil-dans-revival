---
id: hdr-final-leftovers
kind: issue
title: "HDR after the final implementation: the performance A/B and the leftover checks"
state: open
opened: 2026-11-17
updated: 2026-11-22
aliases:
  - HDR output
  - HDR consolidation before the merge
cards:
  - "[[hdr-output]]"
docs:
  - plan-hdr-final.md
  - study-hdr.md
  - plan-hdr-sdr-match.md
---
## Now (2026-11-22)

The consolidation the queue asked for (2026-11-21) was done as plan-hdr-final.md: HDR re-built on copy-fault-trace
with our own tonemapper pass; steps 1-4 built and run 2026-11-22 (HDR-off A/B: no regression seen; the user: works).
Left by the plan's 2026-11-22 update: the local-volume levels, the tonemapper's GPU time, release cleanliness,
periodic logs in release, the performance A/B (HDR on and off against copy-fault-trace), decisions on the small HDR
items, sharpness and grading strength. The queue's HDR rows were not updated after 2026-11-22: whether these happened
is not recorded there.

## Evidence

- Work queue rows (history): "HDR output", "HDR consolidation before the merge", "HDR step 3" (b), "HDR and the Colour
  tab in levels with their own grading LUT", "Regression A/B: hdr against copy-fault-trace".
- plan-hdr-final.md "Progress" (steps 1-4, the map screen, the reference grey fix).

## Timeline

- 2026-11-17: HDR output (route A) started on branch hdr (from copy-fault-trace 22744f1).
- 2026-11-20: the regression A/B hdr vs copy-fault-trace (H34): the same within run-to-run variance; a finer A/B waits
  on the repeatable stress test.
- 2026-11-20: HDR step 3 (b), the game's Brightness changing the UI: launcher "Set to neutral" fix built (carried into
  the final implementation).
- 2026-11-21: level grading LUTs (Hilltop) run; open: Hilltop HDR vs SDR at Highlights 0 / 100 (the old curve's
  settings).
- 2026-11-21: consolidation asked for by the user (sort needed from abandoned, dev-only tooling, a performance A/B,
  then merge only that).
- 2026-11-22: plan-hdr-final.md reviewed; steps 1-4 built and run on copy-fault-trace (e32c55f, e07270f, 1fc38c4,
  7916bd5); the map screen through our pass (c2879b9).
