---
id: scarecrow-obstacle-60fps
kind: issue
title: Scarecrow Fields obstacle tied to 60 FPS (probably the Grain Grinder)
state: open
opened: 2026-11-09
updated: 2026-11-26
aliases: []
cards: []
docs:
  - study-npc-tick-rate.md
  - study-grain-grinder-pushables-fix.md
---
## Now (2026-11-26)

The user (2026-11-09): at 144 FPS one of the level's obstacles cannot be passed; with a 60 FPS cap it can.
study-npc-tick-rate.md 3b names the Grain Grinder pull "the Scarecrow Fields obstacle, probably". Not in the queue
row: the Grain Grinder fix (`GOW3_GRINDER_FIX`, code 236bfa2) was run 2026-11-26 (the user: same feel at 240 and 60
FPS, cannons still push) and is on by default as a launcher fix (003e01b, in 2.5.2). No card covers it. Whether this
closes the report: the user to confirm.

## Evidence

- Work queue row (history): "Scarecrow Fields obstacle tied to 60 FPS"; P18's plan (5): the Grain Grinder (confirmed
  by the user: Dan cannot walk out above ~79 FPS).

## Timeline

- 2026-11-09: reported (the user): not the vblank tick; a 60 FPS cap alone fixes it.
- 2026-11-25: P18 plan (5): Grain Grinder and pushables, same-length Blueprint fixes.
- 2026-11-26: study-grain-grinder-pushables-fix.md; fix built (236bfa2), run (the user: same feel at 240 and 60 FPS);
  on by default (003e01b).
