---
id: intro-pan-stutter
kind: issue
title: "Intro cutscene stutter on a fixed 60 Hz display: uneven frame starts, camera a frame behind (issue #5)"
state: in progress
opened: 2026-11-30
updated: 2026-12-06
aliases:
  - "issue #5"
cards:
  - "[[stale-detect]]"
  - "[[vsync-pace]]"
  - "[[display-lock]]"
  - "[[dt-bank]]"
docs:
  - design-display-lock.md
  - design-stale-read-detector.md
  - study-delta-time-alternation.md
---
## Now (2026-12-06)

Cause found (2026-12-01): with VSync on the game's frame intervals ran in a 6-frame cycle (5-35 ms); its camera moves
by game time but turns a frame late, so the view jumped and wobbled; the movie's out-of-order frames appeared only
under that rhythm. Display lock verified on a fixed 60 Hz display with VSync on (2026-12-02). The queue left open
VSync off (mailbox) snapping and a 2:1 alternation of the camera's step at a steady 60; the DeltaTime bank (fix B)
then ran 2026-12-02 with Mailbox and Fifo at 60 Hz, pans even to 0.009-0.011 px (card dt-bank), on by default
2026-12-06. Not confirmed with the reporter.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #5.
- Card stale-detect (runs 3-4), card display-lock (run 2, verified), card dt-bank (runs 2026-12-02 23:24 / 23:50).

## Timeline

- 2026-11-30: triaged (the user): research.
- 2026-12-01: cause found for the pan (branch stale-read-detector, card stale-detect).
- 2026-12-02: with even pacing the user sees the 30 FPS movie double-strobed in order: no movie-buffer fix unless it
  returns; display lock verified with VSync on (card display-lock).
- 2026-12-02: DeltaTime bank (=1) fix built 23:05, run 23:24 (Mailbox, 60 cap) and 23:50 (Fifo): game dt one value,
  step change max 0.009-0.011 px (card dt-bank).
- 2026-12-06: the bank on by default (the user).
