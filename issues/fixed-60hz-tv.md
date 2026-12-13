---
id: fixed-60hz-tv
kind: issue
title: "60 Hz TV without VRR: drops to 57-59, video freezes, audio dropouts (issue #9)"
state: queued
opened: 2026-11-30
updated: 2026-11-30
aliases:
  - "issue #9"
cards:
  - "[[vsync-pace]]"
  - "[[display-lock]]"
  - "[[frame-limit-parse]]"
---
## Now (2026-11-30)

A 2.5.3 candidate. Videos: with some cap / frame-rate settings on a fixed refresh, movie frames bounce between 33.3
and 16.7 ms; fix: frame caps just below 60 (e.g. 59.997), ideally the display's measured refresh (often not exactly 60
Hz). The remaining stutter: likely asset streaming / IO (later: shader pre-compilation, then our own asset warming).
P20's findings (overlays) apply.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #9.

## Timeline

- 2026-11-30: triaged (the user): a 2.5.3 candidate.
