---
id: off-costs-other
kind: issue
title: "Other off-costs (P15): swapchain clear before a covering blit, xmm saves per guest mutex lock"
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P15
cards:
  - "[[quiet-log]]"
  - "[[dev-tools-build]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-11-24)

Left: the swapchain clear before a covering blit (GPU ~5-35 us); the guest mutex lock saving xmm6-15 (ABI, 3-5 ns per
lock). The first item, the particle flip-guard summary every ~5 s in default launches, went with P5 (1904c41: it
follows `GOW3_FPS_LOG=1`; in v2.5.0).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P15 and P5.

## Timeline

- 2026-11-24: listed; the particle summary item built in P5 (1904c41).
