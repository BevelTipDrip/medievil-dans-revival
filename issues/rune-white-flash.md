---
id: rune-white-flash
kind: issue
title: "First rune: a white flash fills the screen and stays (AMD, FSR 4 native AA) (issue #11)"
state: open
opened: 2026-11-30
updated: 2026-11-30
aliases:
  - "issue #11"
cards:
  - "[[ue4-fsr]]"
---
## Now (2026-11-30)

Not reproducible on the user's NVIDIA PC (with DLSS). The reporter used FSR 4 native AA at 1440p 100 %, ultra, game
01.00, HDR off; the screenshot's scene is flat R=G=B 250/251 (+Inf through the tonemap). Lead (log + code read): a
+Inf colour sample from the flash poisons FSR 4's history (its pre pass clears NaN but keeps +Inf, no reset during
play); possibly not AMD-specific. Check: the reporter's settings on the 4090 at the first rune; reporter: F9 / TAA.
Fix idea: clamp FSR's input / output to finite.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #11.

## Timeline

- 2026-11-30: triaged: research; the +Inf history lead (found).
