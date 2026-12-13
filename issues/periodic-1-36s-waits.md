---
id: periodic-1-36s-waits
kind: issue
title: "Single 8-14 ms spikes every 1.36 s in a static view: the game thread in 1 ms timer-polled waits (parked)"
state: parked
opened: 2026-11-15
updated: 2026-11-16
aliases:
  - static view push-pull (b)
cards:
  - "[[rwlock-fast-path]]"
  - "[[cond-precise-timeout]]"
  - "[[wait-sites]]"
  - "[[wait-trace]]"
  - "[[wpr-capture]]"
---
## Now (2026-11-16)

Kind (b) of the static-view spikes (4K 75 % DLSS, ~230 FPS): the game thread mostly idle in 1 ms timer-woken waits
until stage B or a guest condition-variable waiter wakes it. In the rwlock run they came every 1.36 s exactly (game
frame 7.6-9.7 ms, the game thread running ~2 ms of it), with and without the profiler. Next: the wait site
(`GOW3_WAIT_SITES`) and what runs on a 1.36 s period. Parked 2026-11-15: needs one long undisturbed recording with the
light jitter profile; raise the wait trace's threshold first (~8,600 rows a second may itself cause stalls).

## Ruled out

- The OS and drivers (DPC / ISR steady 0.5-0.8 ms a frame) and CPU starvation (ready-to-run delays under 0.3 ms),
  light jitter profile, 2026-11-15.
- WPR's built-in CPU profile was the observer for the earlier "push-pull" (10.5 % of the game's CPU; card
  wpr-capture).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Small frame-time spikes and push-pull in a
  static view" row.
- Card wait-trace: "The 1.36 s periodic stalls: every game thread waits at once (parked)".

## Timeline

- 2026-11-15: two kinds found with the light jitter profile (jitter-1): (a) streaks, guest rwlock / mutex cost; (b)
  single 8-14 ms spikes, the game thread waiting.
- 2026-11-15: (a) rwlocks fix built 4632e2e, run (card rwlock-fast-path); (b) every 1.36 s (found); parked.
- 2026-11-16: change 2a, timed condition waits to their deadline (e12ffaa): A/B with logs off, RTSS 0.1 % low 193.7 ->
  227.7; the user: "B is legitimately better"; on by default (card cond-precise-timeout).
