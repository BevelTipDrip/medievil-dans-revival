---
id: rcas-black-pixels
kind: issue
title: Black pixelated artifacts with the final RCAS sharpening at 1440p (likely AMD only)
state: open
opened: 2026-11-12
updated: 2026-11-12
aliases:
  - QoL 15
cards: []
---
## Now (2026-11-12)

Borderless and fullscreen show it, windowed not; gone with RCAS off; not at 1080p or 4K. Not reproduced on the RTX
4090, even at a native 1440p output: likely AMD only. Found: the presenter's RCAS runs only when the game image and
the window are the same size (`Gow3Graphics::FsrPassRuns`), so windowed probably never ran it. Suspect, not confirmed:
the half-precision RCAS (`fsr.comp`, `A_HALF`) dividing by zero (`4 * mn4 - 4` on white neighbours) where AMD's native
FP16 gives NaN / negative values. Next: a Shift+F12 dump on the RX 6900 XT or from the reporter, before any fix.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's quality-of-life list" item 15.

## Timeline

- 2026-11-12: reported (the user); not reproduced on the 4090; the FsrPassRuns gate found.
