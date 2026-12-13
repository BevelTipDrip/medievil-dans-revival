---
id: deltatime-bank-vrr
kind: issue
title: "DeltaTime bank under VRR: on by default; display lock under VRR and a retest with data left"
state: in progress
order: 1
opened: 2026-12-03
updated: 2026-12-06
aliases:
  - frame pacing and DeltaTime
  - dt-bank-vrr
cards:
  - "[[dt-bank]]"
  - "[[display-lock]]"
docs:
  - design-dt-bank-vrr.md
  - design-display-lock.md
  - study-delta-time-alternation.md
---
## Now (2026-12-06)

The smoothed bank (`GOW3_DT_BANK=2`) is built (with its exit summary through the runtime's exit paths, 2026-12-04),
run (2026-12-05: on-screen judder 37-38 % -> 13-14 % of frames; the user: "felt good, everything seemed smooth") and
on by default since 2026-12-06 (card dt-bank: the launcher's "Even camera motion", =2 with VRR, =1 without). The
queue's "its default: later" (2026-12-05) is overtaken by the card. Still open from the queue (2026-12-04): display
lock standing aside under VRR (it locks to our own presents), and the display lock / bank retest under VRR with data
and no background video.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Current order" item 1 (2026-12-04 / 05).
- design-dt-bank-vrr.md 5a (the before run: GPU-bound at the cap) and 5b (the `=2` run: flip-trace-20261205-005304,
  PresentMon pm-dtbank-vrr-after.csv).
- Card dt-bank, Evidence: the fixed-60 Hz runs 2026-12-02 23:24 / 23:50 (pans even to 0.009-0.011 px).

## Timeline

- 2026-12-02: the bank (`GOW3_DT_BANK=1`, whole paced periods; issue #5 fix B) fix built 23:05, run 23:24 and 23:50 at
  a fixed 60 Hz: pans even (card dt-bank). Its exit summary line did not print (atexit not run on the game's exit
  path).
- 2026-12-03: design for VRR, branch dt-bank-vrr (design-dt-bank-vrr.md): the whole-period bank stays off under VRR.
- 2026-12-04: the before run under VRR (237 cap, G-Sync, Reflex): GPU-bound at the cap; smoothing halves the uneven
  frames, the display's own gaps the rest (design-dt-bank-vrr.md 5a).
- 2026-12-04: the user's current order puts pacing and DeltaTime first.
- 2026-12-04: `=2` (the smoothed bank) fix built, with the exit summary through the runtime's exit paths (code commit
  3a91ae4).
- 2026-12-05 00:53: `=2` run: rendered steps even, on-screen judder 37-38 % -> 13-14 % of frames; the user: "felt
  good, everything seemed smooth". Its default left for later (queue).
- 2026-12-06: on by default (the user; card dt-bank).
