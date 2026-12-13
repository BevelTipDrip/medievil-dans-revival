---
id: mouse-look
kind: issue
title: "Mouse look: the later steps (drop the yaw fallback, mouse in menus, fixed / scripted cameras)"
state: in progress
opened: 2026-11-03
updated: 2026-11-24
aliases:
  - QoL 3
cards:
  - "[[mouse-input]]"
  - "[[camera-moves]]"
docs:
  - study-mouse-input.md
---
## Now (2026-11-24)

Verified (T-MS10): batched Raw Input reader, auto capture, mouse look on both axes in free areas and Dan-cam (on the
camera tick), mouse buttons and wheel bound in the launcher, sensitivity / ratio / invert in the launcher and the
menu. Later: drop the `GOW3_MOUSE_INPUT_YAW` fallback, mouse in menus (step 3; record menu-mouse-navigation), fixed /
scripted cameras with the camera options' Free mode. The reader's cadence fix (P1, 2c41b0b) is in v2.5.0; no run of it
is recorded.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's quality-of-life list" item 3 and P1.

## Timeline

- 2026-11-03: design approved: the game's PS4 mouse path (`PS4.EnableMouse`), sceMouse from SDL, a yaw hook
  (study-mouse-input.md).
- 2026-11-11: T-MS10 verified (the row's text).
- 2026-11-24: P1: the reader polled ~664 times a second; waits for new input since (run, bf244ca); ~4 ms drains in
  fast movement: 1 ms drains while reports arrive (2c41b0b, fix built).
