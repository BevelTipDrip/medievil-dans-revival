---
id: hdr-review-leftovers
kind: issue
title: "HDR review leftovers (H35): overlay pipeline per UI-brightness value, guest-memory grading reads, shader rebuilds"
state: open
priority: low
opened: 2026-11-20
updated: 2026-11-21
aliases:
  - H35
cards:
  - "[[hdr-output]]"
  - "[[test-patterns]]"
docs:
  - study-hdr.md
---
## Now (2026-11-21)

Not fixed (2026-11-20, H35; low): dev-only test patterns: `Discovery()` / `Listen()` spin on socket errors, the 48 MB
raw-patch buffer never freed (the test patterns were not carried into plan-hdr-final); HDR only: each new
UI-brightness value compiles an overlay pipeline on the present thread (also P7); `ReplaceHdrGrading` reads its block
from guest memory (LANDMINES 29, no guard: the user; also P14); UI brightness off the 10-nit grid snaps on the menu's
first draw; host shaders rebuild on any include change.

## Evidence

- Work queue row (history): "HDR review leftovers".

## Timeline

- 2026-11-20: review H35.
- 2026-11-21: the near-black correction's file poll gone with the correction (H36).
