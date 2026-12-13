---
id: hdr-checks
kind: issue
title: "HDR checks: no HDR while Windows HDR is off; raw PQ screenshots; RTSS text in HDR"
state: open
opened: 2026-11-17
updated: 2026-11-21
aliases: []
cards:
  - "[[hdr-output]]"
docs:
  - study-hdr.md
---
## Now (2026-11-21)

Open: the game must never send HDR while Windows HDR is off (check the display's HDR mode, not only the surface
format; see also hdr-auto-detect, P13); screenshots save raw PQ (SDR screenshots or JXR); RTSS text reads as
10,000-nit red (its own drawing). Done: FSR1 / RCAS on PQ frames runs in SDR mode (run 2026-11-21, the user: works;
H36).

## Evidence

- Work queue row (history): "HDR checks and leftovers".

## Timeline

- 2026-11-17: listed with the HDR work.
- 2026-11-21: RCAS in SDR mode for PQ frames, run (H36).
