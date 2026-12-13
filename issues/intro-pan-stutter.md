---
id: intro-pan-stutter
kind: issue
title: "Intro cutscene stutter on a fixed 60 Hz display: uneven frame starts, camera a frame behind (issue #5)"
state: open
opened: 2026-11-30
updated: 2026-12-13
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
## Now (2026-12-13)

The intro pan is clean at a stable frame rate (the user, 2026-12-13; display lock and the DeltaTime bank, card
dt-bank). Left open: in the game, turning and forward movement update asynchronously, and unstable frame rates make
that behave strangely. Unknown whether it affects other parts of the game. Not yet traced.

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
- 2026-12-13 (the user): intro pan clean with a stable frame rate; turning / forward movement happen asynchronously in the game and unstable frame rates make them behave strangely; unknown whether other areas are affected.
