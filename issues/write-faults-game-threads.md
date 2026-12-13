---
id: write-faults-game-threads
kind: issue
title: Write faults on the game threads (~760 a frame, PC and Deck)
state: open
opened: 2026-11-03
updated: 2026-11-03
aliases: []
cards:
  - "[[hot-pages]]"
  - "[[uffd]]"
  - "[[fault-page-download]]"
docs:
  - plan-linux-deck.md
---
## Now (2026-11-03)

~760 write faults a frame on both machines (530-760 in PC logs; Deck ~760). On the Deck they stretch the game's own
frame (+5.3 ms in slow frames; userfaultfd made it +8.9). Fix to try on the PC: pages that fault every frame stay
writable and are uploaded once a frame (not per binding: the rejected `GOW3_HOT_PAGES` grew to 14k pages, 33 FPS).
First a fault map (which pages / guest sites, how many every frame). May explain part of the PC's isolated 0.1 %
stalls (N-27).

## Evidence

- Work queue row (history): "Write faults on the game threads"; plan-linux-deck.md runs 5-6 (deck-lab).

## Timeline

- 2026-11-03: found on the Deck runs 5-6; the PC idea listed.
