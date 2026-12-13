---
id: preshadow-cheaper-variant
kind: issue
title: "Preshadows kept but cheaper: PS4-1080p-equivalent culling at 4K (variant (a))"
state: open
opened: 2026-10-30
updated: 2026-10-30
aliases:
  - pending fix 1
cards:
  - "[[preshadows-live]]"
docs:
  - study-frame-cost-2026-10-29.md
---
## Now (2026-10-30)

Preshadows are a live switch (N-25, fdd12e8; the cut is the default). Open: variant (a),
`r.Shadow.PreShadowFadeResolution=32;r.Shadow.MinPreShadowResolution=16` (PS4-1080p-equivalent culling at 4K, keeping
them), only if the user wants them on but cheaper. Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Pending fixes (research 2026-10-29)" item 1.

## Timeline

- 2026-10-29: ranked first by the frame-cost study (stage B -0.4 to -0.9 ms in busy views).
- 2026-10-30: done as a live switch (N-25, fdd12e8); variant (a) left open.
