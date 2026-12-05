# GPU profiling: where the 1 % / 0.1 % lows go (branch gpu-profiling, 2026-12-05)

Branch `gpu-profiling` (from `dt-bank-vrr`) holds profiling code we may not keep; findings and fixes go back to the
main line case by case. Related: the transfer audit in plan-work-queue.md ("Current order" item 2), design-dt-bank-vrr.md
(5b: GPU-bound display gaps), plan-frame-pacing.md N-1 / N-2 (the October Nsight runs).

## Why now (the user, 2026-12-05)

- The average sits at the cap; the 1 % / 0.1 % lows are the biggest remaining variance.
- GPU usage at 99 % does not mean nothing is left: the DXGI priority fix (card present/queue-priority) raised the
  average and the 0.1 % lows together without touching any shader.
- The averages and lows have gone up a lot since the October readback / profiler work, so items that looked like
  small wins then (a few tenths of a millisecond, pass breaks, readback waits) may now be a large part of what is left.

## What the October runs found (old builds; re-measure)

- N-1, Nsight Systems, a fight: in the slow frames the GPU worked harder (GPU workload 9.9 ms vs 5.7), not idle; stage B
  waited 2.6 ms a slow frame on the GPU; SM issue 43 %. Overhead high (6.4 ms frames vs ~5).
- N-2, Nsight Graphics GPU Trace: the front end waiting for idle 44-66 % of each fight frame; GPU active time flat while
  frame length varied (idle 0.3-3.7 ms). Led to the barrier work (lean-barriers, narrow-image-stages, ...).
- 2026-12-05 (PresentMon, design-dt-bank-vrr.md 5b): GPU-bound at the Graveyard spot in release too (GPU active 4.30 ms
  vs the cap's 4.22); displayed gaps follow GPU completion (sd ~0.22 ms).

## Built on this branch

- **Debug labels** on the port's own work (`Runtime::Label`, vk_runtime.cpp; dev build only, compiled out of release):
  every buffer copy by kind (`buffer upload`, `buffer upload (precise CPU write)`, `buffer download`, `page table
  upload`, `guest DMA copy`, `HLE copy shader`), buffer fills, image uploads / readbacks / copies / resolves / mip and
  depth-stencil copies (format, size), and every barrier batch (image count, + memory, "ends a pass", the call site).
  Each label spans the transfer's own barrier flush. Colours: uploads green, downloads red, copies blue, barriers
  yellow.
- `GOW3_VK_HOST_MARKERS=1`: only these labels (and the existing host-pass markers). `GOW3_VK_MARKERS=1` also turns on
  the game's own markers, which drain the draw pipe at each one: fine for GPU Trace (per-pass GPU time), wrong for
  timing captures.
- `research/tools/run-game.ps1`: `-Dev` (the dev exe through GOW3_PROBE, as the launcher's Development build),
  `-Labels` (host labels; `-Labels Guest` adds the game's markers), `-Game` (default the launcher's
  `E:\MediEvil\CUSA11227-0102`; the old default pointed at a folder no longer used). Profiling runs need `-NoStats`.
  Launcher-only settings (its app settings, not medievil.ini) are not applied by this script.

## Runs (each needs the user's go; an administrator PowerShell)

1. **Nsight Systems**, Graveyard spot (as the dt-bank runs), ~10 s still then panning:
   `run-game.ps1 -Nsys -Dev -Labels Host -NoStats -Tag nsys-graveyard-1`; F9 starts / stops the capture.
   Per slow frame (present to present at the 1 % / 0.1 % tail): GPU idle waiting for our submission (CPU side), our
   threads blocked on fences / readbacks (sync), or longer GPU work (and which labelled transfers and barriers sit in
   it). Notes: Reflex is off in this mode (precaution from N-1); the WDDM trace stays off (hangs `nsys stop`).
2. **Nsight Graphics GPU Trace**, same view: `run-game.ps1 -Ngfx -Dev -Labels Guest -NoStats -Tag ngfx-graveyard-1`;
   F11 traces 5 frames. Per pass: GPU time, wait-for-idle, SM occupancy; what each of our copies and barriers costs
   on the GPU, and the pass breaks around them. (Clocks locked to base, VSync forced off.)
3. Then the transfer audit's counters (dead readbacks, redundant uploads) if the captures point at transfers.

## Status

- 2026-12-05: labels and script built (release and dev 16:59; the release exe carries none of the label strings).
  Not run.
