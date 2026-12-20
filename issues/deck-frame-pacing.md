---
id: deck-frame-pacing
kind: issue
title: "Deck frame pacing: frames come unevenly with CPU and GPU to spare (tabled)"
state: in progress
opened: 2026-11-17
updated: 2026-12-18
aliases: []
cards:
  - "[[early-frame-eop]]"
  - "[[decode-pacing]]"
  - "[[drain-hybrid]]"
  - "[[thread-nice]]"
  - "[[prep-priority]]"
  - "[[deck-test-tooling]]"
  - "[[dev-tools-build]]"
docs:
  - plan-linux-deck.md
  - study-tooling-off-cost.md
---
## Now (2026-12-18)

Reopened as a Deck profiling session (the user): GPU usage rises a lot with slight changes of view, and frame times
oscillate; places: Cemetery Hill, Scarecrow Fields. The user plays with the Deck's own frame limiter (more stable
than the port's in their experience; the port's limit off).

Run 1 (2026-12-18 22:37, dev AppImage 9692f61, Cemetery Hill, render scale 80 % live, GPU profiler on; log
docs/data/deck-ch-1.log) gave little:
- The per-frame tables were lost: the game had started with `GOW3_FRAME_ROWS=<file>` (tables written at exit), and
  on the Deck the game never exits through its exit path (closing from Steam ends the process; no exit lines in
  any Deck log). The switch to 5 s log reports (`GOW3_FRAME_ROWS=0`) was written after that start.
- The GPU profiler's unit does not carry a comparison between views: a "frame" is a display pass, a varying
  share of frames is profiled, and the per-frame counts are rounded to 0.1. Measured per profiled frame, last 50 s:
  seven blocks at 5.67-5.72 ms with the G-buffer pass as one label of 1.48 ms, then three blocks at 6.2-6.5 ms
  with the G-buffer work under five labels summing 2.45 ms; nearly everything else equal. Which view is which was
  not marked.
- Not controlled: the Deck's GPU clock (automatic). The same work takes less time, and shows a lower usage, at a
  higher clock, so neither timestamps nor usage percent compare between views while the clock moves. Possibly
  part of what the user sees (inferred, not measured).

Next: the same two views with the APU trace beside the run (GPU clock, GPU busy, power, CPU clocks: `deck.sh
trace`), frame statistics as 5 s log reports, and the views named by the user; then once more at a fixed GPU clock.
To build first for the frame trace on the Deck: a clean shutdown when Steam closes the game (or a Quit entry in the
port's menu), since everything written at exit is lost there; also check the launcher's frame-trace and frame-stats
paths on the read-only AppImage.

2026-12-19, the user: go deeper than usage figures: how busy the GPU is within a frame, when it starts its work,
how saturated it is; which CPU threads collide and which take the time (unified memory, 4 cores / 8 threads, a
shared power limit: unknowns the desktop data does not cover).

Survey of the Deck (read-only, 2026-12-19; SteamOS 3.9.5, kernel 7.2.7-valve2-neptune): `perf` 7.1.4,
`trace-cmd` 3.4.0, `umr` 1.0.10, `gdb`, `strace` and Valve's `gpu-trace` daemon (enabled, active, not tracing; its
fixed events: sched_switch, drm vblank, amdgpu_cs_ioctl, amdgpu_sched_run_job, fence_signaled, plus a system-wide
`perf record -Fmax`) are installed; no bpftrace, gpuvis or radeontop. tracefs has the scheduler, power
(cpu_frequency), amdgpu, gpu_scheduler (drm_sched_job_queue / run / done), dma_fence and drm events;
`trace_marker` is world-writable (the daemon sets it). perf_event_paranoid 2; sudo needs the password (the user
runs the sudo steps). amdgpu sysfs: gpu_busy_percent, pp_dpm_sclk; hwmon power1 and freq1.

Tool: `research/tools/deck-trace.sh` (68e1244, on the Deck as ~/MediEvil/deck-trace.sh): `trace-cmd record -C mono`
for N seconds with scheduler switches and wake-ups, cpu_frequency and the GPU job events, then a zstd text report
in ~/medievil-trace. The mono clock is the game's steady_clock, so the frame trace lines up. Not run yet.
Open: a measure of GPU saturation (no per-unit counters on AMD; `umr` can read the GPU's status registers).

## Earlier (2026-11-17)

The user (2026-11-17, release AppImage bda5f7f): frames come unevenly with CPU and GPU to spare. Wanted: the PC's
depth of tracing on the Deck (who waits on whom per frame, stage A / B splits, the present path) and a second look at
the Deck switches that apply there (early_frame_eop, decode_pacing lead 2, drain_hybrid, thread_nice, the draw-prep
priority); maybe a Deck build of its own. Tooling gap: thread sampling and mutex holders are Windows-only (a
signal-based sampler or `perf record` with frame pointers on Linux). The dev vs release A/B on the Deck (off-cost step
3) was not run. Tabled.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Deck frame pacing" row and "Logging and
  trace code with a cost when off" (Deck, 2026-11-17).

## Timeline

- 2026-11-17: release AppImage bda5f7f played on the Deck (no regression seen, CPU use lower); the dev A/B not run
  (the Deck had to charge); its log not pulled.
- 2026-11-17: frame pacing on the Deck tabled.
