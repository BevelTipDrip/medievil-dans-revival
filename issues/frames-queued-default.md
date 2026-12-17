---
id: frames-queued-default
kind: issue
title: "Frames queued: 1 jitters at the cap, 2 or unlimited do not; choose the default (or an adaptive bound)"
state: open
opened: 2026-12-16
updated: 2026-12-16
cards:
  - "[[frames-queued-2]]"
  - "[[submit-split]]"
  - "[[stage-b-core]]"
---
## Now (2026-12-16)

The user, 2026-12-15, static Graveyard view at the 237 cap with GPU headroom: `frames_queued=1` jitters, 2 and
unlimited leave an occasional blip. The user runs 2. The shipped default is 1 ([[frames-queued-2]]).

Left: compare 1 / 2 / unlimited where the GPU is the limit (a view clearly under the cap, e.g. a higher render
scale), with the frame trace: lows and latency. Then either 2 by default or a bound that allows 2 while the GPU
keeps up and tightens to 1 when it falls behind (proposal not written). The card's "never use 0" note is inherited
from another port and untested here.

2026-12-16: frames queued 2 is the default on Windows (card frames-queued-2). First data where the GPU is the limit,
at 2: the 23:09 release run held 226 FPS for 286 s with the 0.1% low at 210-216 and 1 present over 5.0 ms
(graveyard-static-jitter). No run at 1 or unlimited in that view yet.

## Evidence

graveyard-static-jitter (2026-12-15 entries); card frames-queued-2.

## Timeline

- 2026-12-15: the user's switch test at the view.
