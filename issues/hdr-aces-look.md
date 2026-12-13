---
id: hdr-aces-look
kind: issue
title: "HDR: drop or replace the ACES look"
state: open
opened: 2026-11-21
updated: 2026-11-22
aliases: []
cards:
  - "[[hdr-output]]"
docs:
  - plan-hdr-final.md
---
## Now (2026-11-22)

Idea (the user, 2026-11-21): keep the ACES look only if it can be made good; otherwise any alternative HDR look is our
own grading. The user's answer in plan-hdr-final.md (2026-11-22): kept if it costs nothing (useful for debugging),
removed from the menu before release; with ACES selected our code must do no per-frame work beyond the setting check
(reorder `ReplaceHdrGrading`). Whether that was done is not recorded.

## Evidence

- Work queue row (history): "HDR: drop or replace the ACES look".
- plan-hdr-final.md, Answers 2.

## Timeline

- 2026-11-21: idea (the user).
- 2026-11-22: decided in plan-hdr-final.md (Answers 2).
