---
id: hdr-auto-detect
kind: issue
title: "HDR automatic and RequestHdrCurve: report HDR only when Windows HDR is on (P13)"
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P13
cards:
  - "[[hdr-output]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-11-24)

Report HDR only when Windows HDR is on for the monitor (DXGI `GetDesc1`); `RequestHdrCurve` checks env flags, not the
real output (it would set OutputDevice 4 on an SDR swapchain with `hdr_curve=2000`); fold `GOW3_HDR_GAME` into "Allow
HDR output". Overlaps hdr-checks ("never HDR while Windows HDR is off"). Not built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P13.

## Timeline

- 2026-11-24: listed by the performance deep dive.
