---
id: scarecrow-obstacle-60fps
kind: issue
title: Scarecrow Fields obstacle tied to 60 FPS (probably the Grain Grinder)
state: done
opened: 2026-11-09
updated: 2026-12-13
aliases: []
cards: []
docs:
  - study-npc-tick-rate.md
  - study-grain-grinder-pushables-fix.md
---
## Now (2026-12-13)

Done: resolved as far as the user knows (2026-12-13, review-issues-20261213 item 3); reopen if seen again.

## Evidence

- Work queue row (history): "Scarecrow Fields obstacle tied to 60 FPS"; P18's plan (5): the Grain Grinder (confirmed
  by the user: Dan cannot walk out above ~79 FPS).

## Timeline

- 2026-11-09: reported (the user): not the vblank tick; a 60 FPS cap alone fixes it.
- 2026-11-25: P18 plan (5): Grain Grinder and pushables, same-length Blueprint fixes.
- 2026-11-26: study-grain-grinder-pushables-fix.md; fix built (236bfa2), run (the user: same feel at 240 and 60 FPS);
  on by default (003e01b).
- 2026-12-13 (the user): good as far as they know (review item 3).
