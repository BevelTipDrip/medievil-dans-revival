---
id: uma-zero-copy
kind: issue
title: "Handheld fixes for shared memory: zero-copy memory sync on UMA (Steam Deck)"
state: open
opened: 2026-11-03
updated: 2026-11-03
aliases:
  - QoL 9
cards:
  - "[[U2]]"
  - "[[U5]]"
docs:
  - plan-linux-deck.md
  - design-u5-deck-memory.md
  - impl-u2-direct-arena-writes.md
---
## Now (2026-11-03)

On UMA the GPU memory is host visible, so memory sync copies between guest and GPU memory may become zero-copy. The
queue row says "open, after 10" and was not updated since 2026-11-03; the Deck work since (deck-lab) has cards U2
(direct arena writes; kept, off on both measured platforms) and U5 (guest memory as GPU-visible memory, not built).
What is left of this item is not recorded.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's quality-of-life list" item 9.

## Timeline

- 2026-11-03: listed; after item 10 (Linux builds).
