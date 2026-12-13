---
id: spark-power-limit
kind: issue
title: "Spark effects hit the GPU power limit (P17): UE4 separate translucency overdraw"
state: open
opened: 2026-11-24
updated: 2026-11-24
aliases:
  - P17
cards:
  - "[[effects-resolution]]"
docs:
  - study-perf-deepdive-20261123.md
---
## Now (2026-11-24)

Hitting metal (sparks) drives the 4090 to its 450 W limit, clocks -150-200 MHz (the user, 2026-11-24). GPU profile:
the growth is one pass, UE4 separate translucency at effects_resolution 75 (~2.2 ms median, 3.8 ms in slow frames vs
~0.2 ms calm); particle simulation and transfers do not grow. Levers: effects_resolution 50 (the user: too noticeable;
75 % slightly pixelated), `r.EmitterSpawnRateScale` 0.5-0.75 (a boot test), a port-side lower-resolution target for
chosen effects (large), a better depth-aware upsample.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P17;
  research-data/perf-deepdive-20261123/gpu-profile-sparks-20261124.log.
- Card effects-resolution, History (2026-11-24).

## Timeline

- 2026-11-24: reported (the user); GPU profile: separate translucency overdraw (found); the P9 diagnostic in the same
  fights: not a transfer cost.
