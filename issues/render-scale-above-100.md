---
id: render-scale-above-100
kind: issue
title: "Render scale above 100 % at 4K: the framebuffer pool runs out on a level load (issue #2, a feature request)"
state: open
opened: 2026-11-15
updated: 2026-12-13
aliases:
  - "issue #2"
cards:
  - "[[upstream-4k-framebuffer-pool]]"
  - "[[4k-memory]]"
  - "[[live-render-scale]]"
  - "[[deferred-copy-backing]]"
  - "[[copy-fault-trace]]"
---
## Now (2026-12-13)

The deadlock part is resolved (fix 3a84125; the user, 2026-12-13: deadlocks above 100 % and under memory pressure
are gone). Still open (feature request, issue #2): 4K at 200 % runs out of UE4's 512 MB framebuffer pool on a level
load; a 1 GB pool variant is feasible, not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Render scale above 100% at 4K" row; "From
  GitHub issues" #2.
- Stacks docs/data/hang-200pct-stacks-20261115.txt; the copy-fault trace line with no "handled" line.

## Timeline

- 2026-11-15: the tester's 200 % OOM (framebuffer pool) reported; here 200 % hangs on a save load: a deadlock
  (VkRecorder fault -> GPU command thread -> stage A drain -> stage B -> recorder) found with the copy-fault trace.
- 2026-11-15: fix built 3a84125 (deferred copies read the backing view), run: no recorder fault, no hang; the pool
  runs out instead. The 4K 75 % A/B against the baseline inconclusive.
- 2026-11-30: issue #2 relabelled a feature request (the user).
- 2026-12-13 (the user): deadlocks resolved; 200 % still runs out of memory.
