---
id: guest-mutex-srwlock
kind: issue
title: "Guest mutexes on SRWLOCK (change 2b): parked, re-measure on the Deck first"
state: parked
opened: 2026-11-15
updated: 2026-11-16
aliases:
  - change 2b
cards:
  - "[[rwlock-fast-path]]"
  - "[[cond-precise-timeout]]"
  - "[[mutex-holders]]"
---
## Now (2026-11-16)

Measured on the PC (2026-11-16, mutex-test --handoff): small. Hand-off to a sleeping waiter the same (the OS wake
dominates); uncontended lock+unlock 12.5 vs 7.2 ns; no saturated short-hold lock seen in the game; gain ~0.1 % of a
core. The recommendation was not to build; the user (2026-11-16): keep it, parked: on the Deck nearly every thread is
busy, and small per-call costs have added up before. Re-measure on the Deck first (a futex-based prototype as its
equivalent). Also found: a recursive mutex can be destroyed while its own thread holds it (we allow it; recorded in
the test).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Guest mutexes and condition variables,
  change 2b" row.
- `tests/test_mutex.c --bench`, `mutex-test --handoff` (7800X3D, two passes).

## Timeline

- 2026-11-15: plan: guest mutexes on SRWLOCK with an owner field; wait trace: almost all mutex waiting is RHIThread at
  the end-of-frame lock (a hold 2b cannot shorten).
- 2026-11-16: measured (small on the PC); parked by the user, Deck re-measure first.
