# Design: display-locked pacing (fixed refresh)

Branch `display-lock` (from `stale-read-detector` 7027a5f). Status: design, for the user's review. No code yet.

## Why

- Issue #5 (card present/vsync-pace, tooling/stale-detect): with VSync on and nothing pacing the game's frame starts, FIFO's
  full queue braked in bursts (game frames 5-35 ms; the camera, which turns a frame behind its movement, jumped and
  wobbled). vsync-pace keeps the limiter at the display's exact refresh (run 7: game frames 16.4-16.9 ms, no yaw snaps).
- But the exact period is the refresh rounded up to whole microseconds (Reflex's unit): 16,668 us against the display's
  16,667.5. Our releases slide 0.5 us a frame against the vblanks: a full refresh every ~33,000 frames (~9 min). Every
  launch starts in the same phase, so the release point reaches the vblank edge at about the same run time, and while
  it sits there the frames' jitter puts presents either side of the vblank: alternating long / short frames for 10-15 s,
  then clean again. The user's RTSS screenshots (2026-12-01 23:42-23:49, two sessions): the band at 0:04:52-0:05:07 in
  both, clean before and after. A player reported the same by feel ("starts lagging out of nowhere, clears up, comes
  back"). The "VSync off" setting at the refresh (mailbox + the same limiter) and Reflex intervals drift the same way.
- Matching the frequency is not enough: the pacing must hold the display's phase.

## Prior art: MGS2-Lab's Display Lock (read only: MGSHDFix/src/features/mgs2_lab/lab_present_pacer.cpp)

- A time-critical thread timestamps every vblank of the game's output (`IDXGIOutput::WaitForVBlank`, 512 kept, ~2 s at
  240 Hz).
- The refresh grid is fitted, not read from single wake-ups (`VBlankGrid`): each timestamp gets its vblank number (a gap
  of k periods counts k), a least-squares line t = a + b n gives the period, and the line is moved down to the 5th
  percentile of the residuals (the earliest wake-ups, nearest the real vblanks). Irregular intervals (VRR): no grid.
  Their note: single intervals read 239.78-240.13 Hz where PresentMon measured 240.005.
- Each Present is placed a lead (1.0 ms default) before a chosen vblank (every N-th, N = refresh / pacing rate), spun to.
  The chosen vblank moves one refresh later after 3 misses within 60 frames (or 60 frames in a row landing late), one
  earlier after 600 frames more than a refresh early.
- Frame-start steering: the game's next frame start is nudged (at most 0.25 ms a frame) so each frame finishes a margin
  before its Present target; frames slide to a fixed point before their vblank and stay there. An adaptive margin (the
  worst finish of the last 2 s + a set margin) and fast recovery after one late frame.

## Our version

The present thread already releases frames at slots (`PresentThread`, the precise limiter, `PreciseWait`) and the game's
frame starts follow those releases through stage B and the frame EOP label (run 4's chain). Only where the slots come
from changes:

1. **Vblank thread** (Windows): `DisplayVblank`'s output lookup (driver.cpp, the primary monitor's DXGI output) on its
   own time-critical thread, timestamping every `WaitForVBlank` (steady_clock, the flip trace's clock). Ring of 512.
2. **Grid fit**: MGS2's least squares with vblank numbers and the 5th-percentile shift, refitted at most every ~0.5 s
   on the present thread (cheap: 512 points). Pure function in a header, unit-tested with synthetic vblanks (jitter,
   missed wake-ups, a drifted clock).
3. **Slots**: with a fixed-refresh pace (VSync on with the refresh capping the game: vsync-pace's case; or "Display
   refresh" with VSync off) and a fitted grid, each release slot is a chosen vblank less the lead, the chosen vblank
   advancing one refresh per frame (N refreshes for half-refresh caps). No PC-clock period, so no drift: the phase is
   the display's. Without a grid (no output, VRR, too few vblanks yet): vsync-pace's exact period as today.
4. **Buffering** (the user's point): the frames already wait in the request queue for their slot (1-2 frames when the
   game runs faster than the refresh, which it does: ~13.4 ms frames). Slots are display-timed, so the buffered frames
   go out one per refresh; the game's starts are held back by the queue's back-pressure at the same even beat. Steering
   comes in through the queue depth: a frame not ready at its slot is a miss (the chosen vblank moves on, as MGS2); the
   queue running empty for many frames means the lead / margin is too tight.
5. **Lead**: how long before the vblank the present must be made so it latches on that vblank (the present call, the
   NVIDIA DXGI layer's copy in HDR: 0.26 ms with low queue priority, 1.5-2.5 ms without). Default 2.0 ms, a setting /
   switch, then measured (below) and possibly adaptive.
6. **Reflex**: its interval goes to 0 in display-lock mode (our slots pace; Reflex's own clock in whole microseconds
   is the drift). Its low-latency sleep stays.
7. **Precise only**: display lock always uses the precise limiter's wait, whatever the Standard / Precise setting says
   (the user: Standard wobbles everywhere).

Switch: `GOW3_DISPLAY_LOCK` (0 / 1; default to be decided after the runs), lead `GOW3_DISPLAY_LOCK_LEAD_US`.

## Measuring it

- Flip trace: a `vblank` row per vblank (time), and per frame the chosen vblank and the slot (values). A tool reports the
  presents' phase against the fitted grid over the whole run, misses, and chosen-vblank shifts. Event-only log lines
  (grid found / lost, shifts), a summary at exit; no periodic lines.
- Pass: a 15-minute run on fixed 60 Hz (VSync on, and once VSync off) with no band at ~5 minutes or later (RTSS and the
  trace), phase constant, game frame intervals ~16.7 ms, misses ~0. Then Reflex on / off, then 59.94 Hz if available.

## Not in the first step

- Linux / the Deck: no `IDXGIOutput`. Candidates: `VK_EXT_display_control` vblank events, DRM vblank, gamescope's
  timing. The exact-period path stays there until then.
- Frame-start steering of the game itself (MGS2's interval nudge): our back-pressure does it; revisit only if the
  queue-depth data say so.
