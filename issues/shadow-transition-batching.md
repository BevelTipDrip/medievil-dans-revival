---
id: shadow-transition-batching
kind: issue
title: Shadow-map transition batching (re-evaluate after the preshadow cut)
state: open
opened: 2026-10-30
updated: 2026-10-30
aliases:
  - pending fix 9
cards:
  - "[[preshadows-live]]"
docs:
  - study-frame-cost-2026-10-29.md
---
## Now (2026-10-30)

Expected GPU 0.02-0.12 ms (~26-34 D16 transitions each way a frame; batching removes ~55-65 drains but ~0 pass
breaks). Cheapest form: Attachment -> ReadOnly for every written shadow map on the barrier that already ends the
shadow phase. Gate: the summed idle bubble in an existing trace; re-evaluate after item 1 (preshadows, done). Not
built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Pending fixes (research 2026-10-29)" item 9.

## Timeline

- 2026-10-29: ranked by the frame-cost study (item 9).
- 2026-10-30: open, to re-evaluate after item 1.
