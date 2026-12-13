---
id: gpu-lows-at-cap
kind: issue
title: "The 1 % / 0.1 % lows at the cap: GPU time lost to drains, pass breaks and first-use work"
state: in progress
order: 1
opened: 2026-12-05
updated: 2026-12-10
aliases:
  - the 1 % / 0.1 % lows
  - gpu-profiling
cards:
  - "[[queue-priority]]"
  - "[[V4]]"
  - "[[pipeline-warmup]]"
  - "[[perf-diag]]"
  - "[[frame-rows]]"
  - "[[writedata-probe]]"
docs:
  - plan-gpu-profiling.md
  - design-dt-bank-vrr.md
---
## Now (2026-12-10)

The average sits at the cap; the lows are the biggest remaining variance (the user, 2026-12-05). At the Graveyard spot
(4090, 237 cap) they are GPU cost per frame (4.37 ms ordinary, +8 % in the slowest 1 %, no gaps); a third of the GPU
frame is the front end waiting on ~330-345 drains, the ~44 pass-breaking barriers before draws ~0.7 ms of it (base
clock). Done on the way: the stencil plane copy replaced by a clear (card V4, on since 2026-12-06), the shader warm-up
on by default (2026-12-09) with its fetch-shader fix (2026-12-10). Next proposed in plan-gpu-profiling.md: dispatch
drains (a compute queue, or fewer switches). Item 0 (graveyard-static-jitter) comes first since 2026-12-13.

## Ruled out

- Reflex as the cause of the post-load blips: with the Precise limiter (2026-12-08 18:54) they stayed.
- Other processes' GPU work and paging in the post-load blips (JitterGpu capture 2026-12-08: every context is the
  game's).

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Current order" item 1, "The 1 % / 0.1 % lows" (2026-12-05).
- plan-gpu-profiling.md: runs ngfx-graveyard-1..3, nsysl-graveyard-1-1, nsysl-stats-graveyard-1-1, perf-diag logs
  docs/data/perfdiag-graveyard-1.log / -2.log, WPR blips-graveyard-20261206-205645 and blips-gpu-20261208-*.

## Timeline

- 2026-12-05: the user: the lows are the biggest remaining variance; GPU usage at 99 % does not mean nothing is left.
  PresentMon: GPU-bound at the Graveyard spot in release too (GPU active 4.30 ms vs the cap's 4.22). Branch
  gpu-profiling: debug labels and capture script built.
- 2026-12-05 18:56-23:46: Nsight GPU Trace, light Nsight Systems and BAR-write runs: the lows are GPU cost per frame;
  ~345 drains a frame; the BAR traffic (~6.2 MB a frame) is ours and not behind the lows at this GPU-bound spot (run).
- 2026-12-06: GPU Trace with pass labels and perf-diag runs 1-2: ~40 render pass ends a frame, 32 by FlushBarriers;
  the stencil plane copies come from a ClearUAV compute fill (run).
- 2026-12-06: `GOW3_STENCIL_CLEAR` replaces the stencil plane copy; release A/B; on by default since build 20:37 (the
  user: "an obvious win"; card V4).
- 2026-12-06 20:51: blips after loads (WPR Jitter): Reflex's sleep holding frames 10-14 ms, one WRITE_DATA wait on a
  deferred host copy (found).
- 2026-12-08: Precise instead of Reflex: the post-load blips stay (run). JitterGpu capture: our process stops
  submitting; stage A waits for the translation of shaders first seen this session (found).
- 2026-12-08 / 09: `GOW3_PIPELINE_WARMUP=1`: the post-load blips gone (the user); on by default 2026-12-09 with a
  translator fingerprint (card pipeline-warmup).
- 2026-12-10 21:58: warmed pipelines keep the vertex stage's fetch shader (7fe332b): fix built, run (fog right on
  every start).
