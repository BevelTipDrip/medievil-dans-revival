---
id: vsync-pace
title: "With VSync on, the limiter keeps the display's exact refresh period when the refresh caps the game (GOW3_VSYNC_PACE, issue #5)"
digest: "Under VSync never pace by a whole-FPS limit (issue #3 drift): use the exact ResolveFpsPeriodNs(-4) period, also as Reflex's interval; GOW3_VSYNC_PACE=0 for A/B."
area: present
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: G
commits: []
files:
  - gpu/shim/gow3_graphics.h
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - tests/test_graphics_settings.cpp
symbols:
  - VsyncPacePeriodNs
  - current_limit
switches:
  - GOW3_VSYNC_PACE
tests:
  - graphics-settings-test
docs:
  - design-stale-read-detector.md
  - plan-work-queue.md
depends_on:
  - "[[frame-limit-parse]]"
related:
  - "[[precise-limiter]]"
  - "[[vblank-sync]]"
  - "[[stale-detect]]"
checked: 2026-12-01
---
## What it does

Issue #3's rule turned the limiter off when VSync was on and the cap was at or above the display's refresh: a
whole-FPS cap (60 against a 59.94 Hz TV) was a second clock that repeated or dropped a frame every ~16 s. Then FIFO's
image queue was the only brake, and it braked in bursts (issue #5, runs 3-4 on a fixed 60 Hz display): the pipeline
made frames in ~13.4 ms until the swapchain's queue was full, then one present waited two refreshes (34.6 ms) and
the next went through (5.7 ms). The game starts a frame when frame N-1's EOP label is signalled (the chain in card
tooling/stale-detect), so its time step ran 5-35 ms in a 6-frame cycle, and its camera (which turns a frame behind
its movement) jumped and wobbled.

Now, with VSync on and no cap or a cap at or above the refresh (`Gow3Graphics::VsyncPacePeriodNs`), the limiter
keeps the display's exact refresh period from issue #9 (`Gow3DisplayRefreshExact`, rounded up to whole microseconds:
just below the refresh), the same pacing the "VSync off" setting (mailbox + the cap at the refresh) already had,
which the user finds steady. The drift against the display is at most 1 us a frame. Log: "VideoOut: frame limit
59.995 FPS (the display's refresh, 59.997 Hz)".

- Caps below the refresh keep their own pace; VSync off is unchanged.
- With Reflex the period becomes Reflex's minimum interval ("VideoOut: Reflex interval 16668 us (the display's
  refresh, 59.997 Hz)"): Reflex then paces the game's frame starts. Not when the exact refresh is unknown (issue
  #3's rule then).
- `GOW3_VSYNC_PACE=0`: as before (A/B).

## Invariants

- The exact period comes from `ResolveFpsPeriodNs(-4, ...)`; never a whole-FPS limit under VSync (issue #3).
- The limit value shown and used for the slot logic is the whole refresh; `limit_period_ns` carries the exact one.

## Interactions

- frame-limit-parse (issue #9): the exact refresh and `ResolveFpsPeriodNs`.
- precise-limiter: the slot pacing that releases the frames.
- vblank-sync: the display-vblank tick tried first (run 5) and not taken: FIFO's queue still braked in its own phase.
- reflex: with VSync on it used to get interval 0 (the limit zeroed by issue #3's rule): low-latency sleeps, no
  pacing. Now the exact refresh period is its interval.

## History and pitfalls

- 2026-12-01: issue #5 (the pan's camera jumping) traced to FIFO bursts with the limiter off; the user: "VSync off"
  (our limiter at the refresh) is steady, buffering makes it erratic. Deck (Linux, VSync on by default there) needs its
  own run: the same rule applies to it.

## Evidence

- Built 2026-12-01 22:57 (release and dev); graphics-settings-test passes (VsyncPacePeriodNs cases). Not run yet:
  run 6 (VSync on, fixed 60 Hz, the intro pan) is the test: game frames ~16.7 ms, camera steps even, no yaw snaps.
  (overturned 2026-12-01: run 6 did not test it, the first build skipped the pace under Reflex; run 7 at 23:06 ran
  it, below.)
- Run 7 (2026-12-01 23:06, build 23:03 `f6a178a`, trace flip-trace-20261201-230638, VSync on, fixed 60 Hz, Reflex on;
  log "Reflex interval 16668 us (the display's refresh, 59.997 Hz)"): game frames 16.4-16.9 ms (p10-p90, was 5-35),
  presents 16.7 ms flat, camera steps 18.4-20.3 (was 6-40); in the pan yaw snaps (> 0.3 deg off the local median)
  0 of 1,860 frames (run 4: 347 of 1,380), movement steps > 50 % off 4 (run 4: 481). Fix run; the user's view pending.
  Not yet run: Reflex off (our limiter's path: AMD, Intel, the Deck).
- Run 6 (2026-12-01 23:00, trace flip-trace-20261201-230057): not a test of this. The user's setup has Reflex on, and the
  first build skipped the pacing under Reflex ("frame limit 0 FPS", "Reflex sleep mode, minimum interval 0 us"):
  the user saw no change. Since 2026-12-01 23:03 (build) the period applies under Reflex too.
- Runs 3-5 (card tooling/stale-detect, vblank-sync): the cause and the rejected display-vblank tick. They had
  Reflex on with interval 0 as well.
