---
id: quit-menu-recorder-hang
kind: issue
title: "Hang at \"quit to main menu\": a recorder fault waits on the GPU command thread (one occurrence)"
state: parked
opened: 2026-11-08
updated: 2026-12-13
aliases: []
cards:
  - "[[deferred-copy-backing]]"
  - "[[copy-fault-trace]]"
---
## Now (2026-12-13)

Parked: one occurrence (2026-11-08), not seen since. The user (2026-12-13): the 200 % deadlock and the deadlocks
above 100 % / under memory pressure are resolved; this hang has the same wait chain that fix 3a84125 (deferred
copies read the backing view) removed. Reopen if a hang at "quit to main menu" is seen again.

## Evidence

- Work queue row (history): "Hang at quit to main menu".
- Stacks docs/data/u1-hang-recorder-fault-20261108.txt.

## Timeline

- 2026-11-08: found (not the frame map: not on any stack).
- 2026-11-15: the same chain in the 200 % hang; fix built 3a84125, run (card deferred-copy-backing).
- 2026-12-13 (the user): the 200 % deadlock and deadlocks above 100 % or under high memory pressure are resolved.
