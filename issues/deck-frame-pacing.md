---
id: deck-frame-pacing
kind: issue
title: "Deck frame pacing: frames come unevenly with CPU and GPU to spare (tabled)"
state: in progress
opened: 2026-11-17
updated: 2026-12-18
aliases: []
cards:
  - "[[early-frame-eop]]"
  - "[[decode-pacing]]"
  - "[[drain-hybrid]]"
  - "[[thread-nice]]"
  - "[[prep-priority]]"
  - "[[deck-test-tooling]]"
  - "[[dev-tools-build]]"
docs:
  - plan-linux-deck.md
  - study-tooling-off-cost.md
---
## Now (2026-12-18)

Reopened as a Deck profiling session (the user): GPU usage rises a lot with slight changes of view, and frame times
oscillate; places: Cemetery Hill, Scarecrow Fields. The user plays with the Deck's own frame limiter (more stable
than the port's in their experience; the port's limit off).

Run 1 (2026-12-18 22:37, dev AppImage 9692f61, Cemetery Hill, render scale 80 % live, GPU profiler on; log
docs/data/deck-ch-1.log) gave little:
- The per-frame tables were lost: the game had started with `GOW3_FRAME_ROWS=<file>` (tables written at exit), and
  on the Deck the game never exits through its exit path (closing from Steam ends the process; no exit lines in
  any Deck log). The switch to 5 s log reports (`GOW3_FRAME_ROWS=0`) was written after that start.
- The GPU profiler's unit does not carry a comparison between views: a "frame" is a display pass, a varying
  share of frames is profiled, and the per-frame counts are rounded to 0.1. Measured per profiled frame, last 50 s:
  seven blocks at 5.67-5.72 ms with the G-buffer pass as one label of 1.48 ms, then three blocks at 6.2-6.5 ms
  with the G-buffer work under five labels summing 2.45 ms; nearly everything else equal. Which view is which was
  not marked.
- Not controlled: the Deck's GPU clock (automatic). The same work takes less time, and shows a lower usage, at a
  higher clock, so neither timestamps nor usage percent compare between views while the clock moves. Possibly
  part of what the user sees (inferred, not measured).

Next: the same two views with the APU trace beside the run (GPU clock, GPU busy, power, CPU clocks: `deck.sh
trace`), frame statistics as 5 s log reports, and the views named by the user; then once more at a fixed GPU clock.
To build first for the frame trace on the Deck: a clean shutdown when Steam closes the game (or a Quit entry in the
port's menu), since everything written at exit is lost there; also check the launcher's frame-trace and frame-stats
paths on the read-only AppImage.

## Earlier (2026-11-17)

The user (2026-11-17, release AppImage bda5f7f): frames come unevenly with CPU and GPU to spare. Wanted: the PC's
depth of tracing on the Deck (who waits on whom per frame, stage A / B splits, the present path) and a second look at
the Deck switches that apply there (early_frame_eop, decode_pacing lead 2, drain_hybrid, thread_nice, the draw-prep
priority); maybe a Deck build of its own. Tooling gap: thread sampling and mutex holders are Windows-only (a
signal-based sampler or `perf record` with frame pointers on Linux). The dev vs release A/B on the Deck (off-cost step
3) was not run. Tabled.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Deck frame pacing" row and "Logging and
  trace code with a cost when off" (Deck, 2026-11-17).

## Timeline

- 2026-11-17: release AppImage bda5f7f played on the Deck (no regression seen, CPU use lower); the dev A/B not run
  (the Deck had to charge); its log not pulled.
- 2026-11-17: frame pacing on the Deck tabled.
