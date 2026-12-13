---
id: quiet-log
title: GOW3_FPS_LOG gates the periodic log lines (FPS line, particle guard summary); default off, =1 on
digest: "GOW3_FPS_LOG gates the 5 s FPS line and the particle guard summary: off unless =1 (since P5), so a default launch prints no periodic log line."
area: runtime
status: active
platforms: all
default_windows: off
default_deck: off
origin: ours
class: S
commits:
  - f53f76b
  - 1904c41
files:
  - gpu/shim/gow3_overlay.cpp
  - src/runtime_extra.c
symbols:
  - LogPresent
  - particle_guard_report
switches:
  - GOW3_FPS_LOG
tests: []
docs:
  - plan-linux-deck/plan-linux-deck-62-cemetery-hill-heavier-than-before.md
depends_on: []
related:
  - "[[particle-flip-guard]]"
---
## What it does

Upstream's `GOW3_FPS_LOG` printed "Perf: N FPS, worst frame N ms" every 5 s whenever the variable existed, and the
launcher always set it (`env.setdefault('GOW3_FPS_LOG', '1')`), so no value turned it off. `f53f76b` made `0` turn
it off and skip the particle flip guard's summary (every 1,200 simulations) with it, for runs with no periodic log
line (the user, 2026-11-08: Deck pacing judged without any measurement on). Since 2026-11-16 (`21886b6`) the line
prints only with `GOW3_FPS_LOG=1` (`FpsLogOn`, which also gates the UE4 motion / upscaler periodic lines) and the
launcher no longer sets it; since P5 the particle summary follows the same rule. A default launch prints no
periodic line; `GOW3_FPS_LOG=1` in extra-env.txt turns them on for a benchmark. Frame stats stay off by their own
switch.

## Invariants

- Since 2026-11-16 (dev-tools-build) the FPS line is off unless `GOW3_FPS_LOG=1` (`FpsLogOn`); the launcher no
  longer sets it. Since P5 (2026-11-24) the particle guard summary follows the same rule: printed only with
  `GOW3_FPS_LOG=1`, so a default launch has no periodic line (until then it printed unless the value was `0`).
- A particle guard switch (toggle file) still prints its line when quiet.

## Interactions

- particle-flip-guard: only its periodic summary is skipped; the guard itself is unchanged.

## Evidence

- Fix built `f53f76b`, not run.

## History and pitfalls

- `getenv(...) != nullptr` made `GOW3_FPS_LOG=0` mean on.
- 2026-11-16 to P5: the FPS line defaulted off but the particle summary still printed every ~5 s in a default launch
  (it was quiet only with `0`; offcost/runtime-src.md item 2).
- 2026-12-13: What it does "the launcher always sets it ... `0` turns it off; `GOW3_FPS_LOG=0` in extra-env.txt
  for a quiet run" corrected to "off unless `=1` since `21886b6` (2026-11-16), the launcher no longer sets it"
  (gow3_overlay.cpp `FpsLogOn`, the medievil_launcher.py comment, gpu-profiling; this card's Invariants).
