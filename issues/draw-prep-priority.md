---
id: draw-prep-priority
kind: issue
title: "Draw-prep workers starved at IDLE priority: an A/B of idle / below / normal under load"
state: open
opened: 2026-11-15
updated: 2026-11-16
aliases: []
cards:
  - "[[prep-priority]]"
  - "[[prep-workers-2]]"
docs:
  - study-deck-other-threads.md
---
## Now (2026-11-16)

The draw-preparation scanner and its 8 workers run at IDLE priority (`PrepThreadPriority` -> `MakeBackground`) and are
starved by other processes (claude.exe / git, sqlservr, MsMpEng, steamwebhelper, copilotapp); stage A then prepares
the draws itself. Experiment: a `cpu_hog.py` burst-load tool, then an A/B of the default (IDLE) vs
`GOW3_PREP_PRIORITY=below` vs a new `normal` option. The user (2026-11-16): the draw-prep priority experiment later.
Card prep-priority: read the unprepared cause split first.

## Evidence

- Work queue rows (history): "Draw-prep workers starved at IDLE priority", "RHIThread waits" (decisions 2026-11-16).

## Timeline

- 2026-11-15: found in stage A clusters.
- 2026-11-16: RHIThread study: neither stage saturated; the draw-prep priority experiment later (the user).
