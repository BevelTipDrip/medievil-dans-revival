---
id: hdr-review-leftovers
kind: issue
title: "HDR review leftovers (H35): overlay pipeline per UI-brightness value, guest-memory grading reads, shader rebuilds"
state: open
priority: low
opened: 2026-11-20
updated: 2026-12-13
aliases:
  - H35
cards:
  - "[[hdr-output]]"
  - "[[test-patterns]]"
docs:
  - study-hdr.md
---
## Now (2026-12-13)

The test-pattern items are dropped: the test patterns are no longer used (the user, 2026-12-13). Still open (low,
HDR only): each new UI-brightness value compiles an overlay pipeline on the present thread (also P7);
`ReplaceHdrGrading` reads its block from guest memory (LANDMINES 29, no guard; also P14); UI brightness off the
10-nit grid snaps on the menu's first draw; host shaders rebuild on any include change.

## Evidence

- Work queue row (history): "HDR review leftovers".

## Timeline

- 2026-11-20: review H35.
- 2026-11-21: the near-black correction's file poll gone with the correction (H36).
- 2026-12-13 (the user): the test-pattern items are resolved / no longer used (review item 4).
