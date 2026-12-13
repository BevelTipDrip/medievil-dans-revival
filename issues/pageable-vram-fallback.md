---
id: pageable-vram-fallback
kind: issue
title: "GTX 1080 Ti: crash after beating a stage, no pageable video memory (issue #5)"
state: open
opened: 2026-11-30
updated: 2026-11-30
aliases:
  - "issue #5"
cards: []
---
## Now (2026-11-30)

The crash half of issue #5: the card has no pageable video memory (the user confirmed the 1080 Ti lacks it), and some
performance fixes rely on it. Needs research on a fallback; worth doing (the port is fast enough for much older
hardware). The intro stutter half is intro-pan-stutter.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #5.

## Timeline

- 2026-11-30: triaged (the user): research.
