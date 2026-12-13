---
id: overlay-pacing-60
kind: issue
title: "Uneven pacing at a 60 FPS lock: the overlays (which one, and the 237 case) (P20)"
state: open
opened: 2026-11-26
updated: 2026-11-29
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
## Now (2026-11-29)

Confirmed 2026-11-28: the overlays caused the uneven pacing at a 60 FPS lock (overlays off: on-screen sd 0.038 ms, 1 %
low 59.5, 0.1 % low 59.0; our presents flat in both). The queue leaves open which overlay and the 237 case. Since then
(cards and git, not the queue): the graphics queue at LOW global priority on Windows + NVIDIA (card queue-priority,
2026-11-29: the DXGI layer's copy 1.97 -> 0.26 ms per flip, HDR10 1 % low 160 -> 209, confirmed; verified through the
launcher setting), and the Reflex marker work retired. Whether that closes the 237 case: the user to decide.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P20.
- study-p20-60fps-pacing.md section 16; research-dxgi-layer-2026-11-29.md.

## Timeline

- 2026-11-26: reported (the user): at a 60 FPS lock the NVIDIA overlay shows 1 % lows ~51 FPS and VRR flicker; RTSS
  shows 59-60.
- 2026-11-28: study; F1 runs of early display release rejected (card early-label); confirmed: the overlays cause it.
- 2026-11-29: graphics queue at LOW priority (card queue-priority): confirmed, then verified through the launcher
  setting; Reflex marker work retired (e078578).
