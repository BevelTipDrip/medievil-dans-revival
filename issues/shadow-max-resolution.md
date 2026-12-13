---
id: shadow-max-resolution
kind: issue
title: "r.Shadow.MaxResolution=1024 (Min kept at 512): a risk to the 0.1 % lows"
state: open
opened: 2026-10-30
updated: 2026-10-30
aliases:
  - pending fix 11
cards:
  - "[[graphics-quality-sync]]"
docs:
  - study-frame-cost-2026-10-29.md
---
## Now (2026-10-30)

Expected 0-5 % in heavy play (removes ~17-28 atlases and their transitions). Risks: per-object shadows from 504 to 256
for most objects; point / spot maps resize with screen size again (the c2ad62e flicker and T-C2 hitch mechanism),
which could worsen the 0.1 % lows. Only after item 1; stop on any re-creation storm. Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Pending fixes (research 2026-10-29)" item 11.

## Timeline

- 2026-10-29: ranked by the frame-cost study (item 11).
- 2026-10-30: open, after item 1.
