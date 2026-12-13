---
id: quit-menu-recorder-hang
kind: issue
title: "Hang at \"quit to main menu\": a recorder fault waits on the GPU command thread (one occurrence)"
state: open
opened: 2026-11-08
updated: 2026-11-15
aliases: []
cards:
  - "[[deferred-copy-backing]]"
  - "[[copy-fault-trace]]"
---
## Now (2026-11-15)

One occurrence (2026-11-08, run u1-frame-map, render scale 80): a small guest copy replayed on `gow3:VkRecorder`
read-faulted; the recorder is not a GPU-side thread, so the fault waits on the GPU command thread, which waits for
stage B to drain, which waits for the recorder; UE4's watchdog ended the game after 120 s. The queue: "found; fix to
propose". The same wait chain was the 200 % hang of 2026-11-15, whose fix 3a84125 (deferred copies read the backing
view) is built and run; whether it covers this case is not recorded.

## Evidence

- Work queue row (history): "Hang at quit to main menu".
- Stacks docs/data/u1-hang-recorder-fault-20261108.txt.

## Timeline

- 2026-11-08: found (not the frame map: not on any stack).
- 2026-11-15: the same chain in the 200 % hang; fix built 3a84125, run (card deferred-copy-backing).
