---
id: repeatable-stress-test
kind: issue
title: A repeatable stress test for A/Bs (recorded route, flip trace, lows per run)
state: open
opened: 2026-11-15
updated: 2026-11-20
aliases: []
cards:
  - "[[flip-trace]]"
docs:
  - study-fork-spacepepperoni.md
---
## Now (2026-11-20)

The user (2026-11-15): static-view screenshots and free movement cannot compare 0.1 % lows. Pieces: `GOW3_PAD_RECORD`
/ `GOW3_PAD_REPLAY` (runtime_pad.c) and `GOW3_FLIP_TRACE`. Gaps: timestamps drift after a load (adopt spacepepperoni's
frame-stamped recorder, 989ee5d / 1ecdd89); the pad only, not the mouse; F9 starts the recording and also cycles the
UE4 upscaler. Plan: a save at a fixed spot, a recorded route through a busy area (panning, combat), the flip trace,
and a script giving average, 1 % / 0.1 % lows, worst frames and spike counts per run. The finer HDR regression A/B
waits on it (2026-11-20). Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "A repeatable stress test for A/Bs" row;
  "Regression A/B: hdr against copy-fault-trace" row.

## Timeline

- 2026-11-15: asked for by the user.
- 2026-11-20: the hdr vs copy-fault-trace A/B left at run-to-run variance; a finer A/B waits on this.
