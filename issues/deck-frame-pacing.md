---
id: deck-frame-pacing
kind: issue
title: "Deck frame pacing: frames come unevenly with CPU and GPU to spare (tabled)"
state: parked
opened: 2026-11-17
updated: 2026-11-17
aliases: []
cards:
  - "[[early-frame-eop]]"
  - "[[decode-pacing]]"
  - "[[drain-hybrid]]"
  - "[[thread-nice]]"
  - "[[prep-priority]]"
  - "[[deck-test-tooling]]"
  - "[[dev-tools-build]]"
docs:
  - plan-linux-deck.md
  - study-tooling-off-cost.md
---
## Now (2026-11-17)

The user (2026-11-17, release AppImage bda5f7f): frames come unevenly with CPU and GPU to spare. Wanted: the PC's
depth of tracing on the Deck (who waits on whom per frame, stage A / B splits, the present path) and a second look at
the Deck switches that apply there (early_frame_eop, decode_pacing lead 2, drain_hybrid, thread_nice, the draw-prep
priority); maybe a Deck build of its own. Tooling gap: thread sampling and mutex holders are Windows-only (a
signal-based sampler or `perf record` with frame pointers on Linux). The dev vs release A/B on the Deck (off-cost step
3) was not run. Tabled.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Deck frame pacing" row and "Logging and
  trace code with a cost when off" (Deck, 2026-11-17).

## Timeline

- 2026-11-17: release AppImage bda5f7f played on the Deck (no regression seen, CPU use lower); the dev A/B not run
  (the Deck had to charge); its log not pulled.
- 2026-11-17: frame pacing on the Deck tabled.
