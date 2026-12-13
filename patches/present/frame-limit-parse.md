---
id: frame-limit-parse
title: Any frame limit 20-1000 accepted (an unlisted value such as 119 had become unlimited); 119 / 200 / 237 in the menus
digest: "Values outside FpsLimits and 20-1000 silently mean unlimited: add a new negative auto code to FpsLimits and ResolveFpsLimit together; check the frame limit log."
area: present
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: G
commits:
  - fafe997a8f
files:
  - gpu/shim/gow3_graphics.h
  - gpu/shim/gow3_settings.cpp
  - gpu/shim/gow3_overlay.cpp
  - launcher/medievil_launcher.py
  - tests/test_graphics_settings.cpp
symbols:
  - ParseFpsLimit
  - FpsLimits
  - IndexOf
  - FPS_LIMITS
switches: []
tests:
  - T-F26
  - T-F27
docs:
  - fix-inventory/fix-inventory-07-frame-pacing-and-present.md
  - plan-stage-b-split/plan-stage-b-split-21-t-hz4-hzb-remap.md#t-f2-which-barriers-break-the-passes-log-t-f2-barrier-breaks-trace-33
  - plan-stage-b-split/plan-stage-b-split-21-t-hz4-hzb-remap.md#t-f27-the-capped-mode-that-works-and-the-launcher-consolidation-2026-10-25
depends_on: []
related:
  - "[[vrr-auto-limits]]"
  - "[[reflex]]"
  - "[[vsync-control]]"
checked: 2026-11-07
---
## What it does

`medievil.ini`'s `fps_limit` goes through `Gow3Graphics::ParseFpsLimit` (`gow3_graphics.h`, called from
`gow3_settings.cpp` when the ini is read). That function (upstream's) kept only the listed values (`FpsLimits`) and
turned anything else into 0, meaning unlimited. It now also keeps any value from 20 to 1000. `fafe997` also added 119
and 237 to the in-game menu and the launcher: one under half and three under the full refresh of a 240 Hz G-Sync
display. No switch: the parse runs on every start.

## Invariants

- Any value in `FpsLimits` (the negative auto values included), or 20-1000, is returned unchanged. Anything else
  (1-19, over 1000, any other negative) is 0, unlimited, silently. A new auto code (another negative value) must be
  added to `FpsLimits` and `ResolveFpsLimit` together, or the parse makes it unlimited.
- An unlisted value is kept and applied, but the in-game `ChoiceRow` has no label for it. Changing the choice in the
  menu replaces it.
- `current_limit` caps the result at 1000 only for the toggle-file cap. A parsed limit at or above the vblank tick
  still becomes 0 there.
- Unit test: `tests/test_graphics_settings.cpp` checks 240 and 75 are kept and 5 gives 0.

## Interactions

- vrr-auto-limits: the auto values are listed, so this change does not affect them. The fixed 119 is the T-F27
  setting.
- reflex: an unlimited parse means Reflex interval 0, the T-F26 log line.

## Evidence

- T-F26: a 119 cap was meant, but the log showed "Reflex interval 0", so the run was uncapped: 240 avg, 1% low 200,
  0.1% 180.
- T-F27 then ran the 119 cap: the user, "looks great, huge improvement". This confirms the value now reaches the
  limiter.

## History and pitfalls

- The bug was silent: no log line says a value was rejected. Check the log for "VideoOut: frame limit N FPS", or with Reflex
  "Swapchain: Reflex sleep mode, minimum interval N us" (with Reflex the VideoOut line always says 0: the driver
  paces), whenever an ini limit is changed by hand.
- 2026-11-28 (P20): 200 added to `FpsLimits`, the in-game labels and the launcher (`FPS_LIMITS`), for a cap below
  what the GPU sustains in heavy 4K views; study-p20-60fps-pacing.md section 20.
- 2026-11-30 (issue #9): the display's exact refresh (`Gow3DisplayRefreshExact`, SDL's numerator / denominator, logged
  "GPU: vblank follows ... (exactly 59.940 Hz)") and `Gow3Graphics::ResolveFpsPeriodNs`. On a fixed-refresh display
  (VRR unticked) Auto refresh (-2) / Auto half (-3), Half display refresh (-1) and the new **-4 "Display refresh (fixed
  refresh)"** use an exact period rounded up to whole microseconds, just below the refresh (60.000 Hz -> 16,667 us;
  59.94 Hz -> 16,684 us). The limiter carries it as `limit_period_ns` (Reflex interval in us, the Precise limiter in ns;
  0 in Reflex mode, one clock). The VSync rule (a cap at the refresh with VSync on is dropped) is unchanged. Test:
  tests/test_graphics_settings.cpp. Fix built, not run.
