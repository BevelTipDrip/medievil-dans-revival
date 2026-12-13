---
id: render-scale-above-100
kind: issue
title: "Render scale above 100 % at 4K: the framebuffer pool runs out on a level load (issue #2, a feature request)"
state: open
opened: 2026-11-15
updated: 2026-11-30
aliases:
  - "issue #2"
cards:
  - "[[upstream-4k-framebuffer-pool]]"
  - "[[4k-memory]]"
  - "[[live-render-scale]]"
  - "[[deferred-copy-backing]]"
  - "[[copy-fault-trace]]"
---
## Now (2026-11-30)

Relabelled a feature request (issue #2, 2026-11-30). (1) 4K 200 % (a tester, RTX 5090): UE4 runs out of its 512 MB
framebuffer pool on a level load (LowLevelFatalError); confirmed as UE4 running out of VRAM; larger pools above 4K
need GBs more; a 1 GB pool variant is feasible, not built (8K internal judged not worth it, the user). (2) The 200 %
hang here (a recorder fault deadlock): fix built 3a84125, run (200 % at 4K three times, no hang; card
deferred-copy-backing), not verified by the user.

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
