---
id: stage-a-copy-faults
kind: issue
title: Stage A copy faults that stall for 1-3 ms (4K 150-200 %)
state: open
opened: 2026-11-15
updated: 2026-11-15
aliases: []
cards:
  - "[[copy-fault-trace]]"
  - "[[decommit-keep-access]]"
  - "[[M1]]"
---
## Now (2026-11-15)

Stage A's own guest copies (`CopySparseMemory` on the GPU command thread) sometimes fault on a page that is neither a
GPU-modified buffer nor an image readback; handled inline, but at 4K 200 % two took 1.05 and 2.85 ms (Dan's Crypt), at
150 % up to 0.2 ms (6 faults in 10 min). Guess, not checked: pool pages UE4 just decommitted and recommitted, set up
again by the runtime's fault handler on first touch. Next: name the handler that resolves them and time it; count them
at 100 % on the PC and the Deck. The user: may matter more on lower-spec hardware.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Stage A copy faults" row (copy-fault trace,
  2026-11-15).

## Timeline

- 2026-11-15: found with the copy-fault trace.
