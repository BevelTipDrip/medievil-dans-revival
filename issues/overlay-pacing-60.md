---
id: overlay-pacing-60
kind: issue
title: "Uneven pacing at a 60 FPS lock: the overlays (which one, and the 237 case) (P20)"
state: done
opened: 2026-11-26
updated: 2026-12-13
aliases:
  - P20
cards:
  - "[[queue-priority]]"
  - "[[early-label]]"
  - "[[reflex]]"
docs:
  - study-p20-60fps-pacing.md
  - research-dxgi-layer-2026-11-29.md
---
## Now (2026-12-13)

Done: resolved as far as the user knows (2026-12-13, review-issues-20261213 item 3); reopen if seen again.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P20.
- study-p20-60fps-pacing.md section 16; research-dxgi-layer-2026-11-29.md.

## Timeline

- 2026-11-26: reported (the user): at a 60 FPS lock the NVIDIA overlay shows 1 % lows ~51 FPS and VRR flicker; RTSS
  shows 59-60.
- 2026-11-28: study; F1 runs of early display release rejected (card early-label); confirmed: the overlays cause it.
- 2026-11-29: graphics queue at LOW priority (card queue-priority): confirmed, then verified through the launcher
  setting; Reflex marker work retired (e078578).
- 2026-12-13 (the user): good as far as they know (review item 3).
