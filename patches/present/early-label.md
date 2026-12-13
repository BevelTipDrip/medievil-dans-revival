---
id: early-label
title: Display buffer freed when the next flip is released, not after its present (GOW3_EARLY_LABEL, P20)
digest: "Rejected: freeing the display buffer at release worsened lows and pan judder at every cap (a frame more ahead); with it on, CompleteFlip must not reset labels."
area: present
status: rejected
platforms: all
default_windows: off
default_deck: off
origin: ours
class: G
commits: []
files:
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - gpu/shadps4/core/libraries/videoout/driver.h
symbols:
  - EarlyLabel
  - ReleasePrevBuffer
  - CompleteFlip
  - DropFlip
  - prev_index
  - buffer_labels
switches:
  - GOW3_EARLY_LABEL
tests:
  - P20 A1
docs:
  - study-p20-60fps-pacing.md
depends_on: []
related:
  - "[[reflex]]"
  - "[[inline-present]]"
  - "[[newest-frame]]"
  - "[[menu-idle-redraw]]"
  - "[[frames-queued-2]]"
checked: 2026-11-28
---
## What it does

The guest renders each frame into a display buffer, and its GPU stream starts with a wait for that buffer's label.
Stock shadPS4 resets the previous buffer's label in `CompleteFlip`, right after the present. So every frame's GPU
work (stage B was blocked on the label) was released at the very instant the previous frame was presented, and it
raced the driver's present-time GPU work. At a 60 cap, P20 run A1 (2026-11-28) measured our presents flat (sd 0.019
ms, 1% low 59.7 FPS). On screen the spread was sd 0.366 ms, 1% low 53.3 and 0.1% low 51.1 FPS: the frames were
displayed 0.4-3.8 ms after their present, following `msUntilRenderComplete`.

With `GOW3_EARLY_LABEL=1`, `ReleasePrevBuffer` runs in `Flip` (the release to the present) and in `DropFlip`
instead of `CompleteFlip`. The next frame then renders while the present waits for the cap, not on top of the
present. The start-up line is "VideoOut: display buffer freed ...". Built 2026-11-28 (`71ccb8d`), run the
same day: worse (Evidence); off, the code stays behind the switch.

## Invariants

- Each buffer's label is reset exactly once per flip that moves past it. With the switch on, `CompleteFlip` must
  not reset labels: by then the guest may have rendered a newer frame into that buffer, with its label back at 1
  ("Out of order flip IRQ").
- Safe because `PrepareFrame` copied the buffer's contents into the presenter's frame on the draw scheduler, before
  any later guest write to it in stream order (texture cache barriers). Newest-frame mode completed flips even
  earlier, at queue time, on the same grounds.
- Requests with `completed` set (newest-frame mode) keep the stock order (`EarlyLabel` is false for them), so one
  thread owns `prev_index` in each mode.
- Idle redraws (`DrawLastFrame`) present the presenter's last frame, never a guest buffer: unaffected.

## Interactions

- reflex / precise limiters: the label no longer waits for the limiter's sleep. Check that the game does not run
  further ahead: the flip trace's submit(N) to present_start(N) must not grow (A1: ~32.5 ms at 60).
- frames-queued-2 (`frames_queued=2`, in the user's ini during A1): also lets the game run ahead; to be judged
  together.

## History and pitfalls

- P20 (2026-11-28): uneven pacing at a 60 cap with lots of headroom. The study first suspected the limiter, Reflex
  or a display divisor (60 = 240 / 4). PresentMon showed our presents flat and the spread after the present.
- Newest-frame mode's T-L5 run 1 learned the same coupling from the other side: with completion at the present,
  the guest waited for its display buffer's label.

## Evidence

- P20 A1 (study-p20-60fps-pacing.md section 13): the race found, stock order.
- F1 runs (2026-11-28 02:22-02:37, five launches by the user: a first check of the behaviour, judged by the overlays and on
  screen, no trace or PresentMon by design): worse at every cap. 1% lows ~50 FPS at 60 (A1 stock: 53),
  in the 80s at a 119 cap, as low as 150 at 237, very visible judder when panning where it was smooth before;
  flicker arguably worse.
- Why (inferred from code and A1's timings, not measured): with Reflex the release of flip N comes right after
  the present of N-1 (the vblank thread is inside that present until then). So `Flip`'s reset still lands on a
  present boundary: it frees the buffer one whole flip earlier than `CompleteFlip` did, not at another point of
  the interval. The next frame's GPU work still starts at a present, and the game now runs one frame further
  ahead (two flips queued at the vblank thread): more latency, uneven game-time steps (the panning judder).
