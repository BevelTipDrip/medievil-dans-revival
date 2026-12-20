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

## System traces at Cemetery Hill (2026-12-19)

Two 15 s system-wide traces (research/tools/deck-trace.sh, analysed with research/tools/deck_trace.py), release
AppImage f06a34c, render scale 100 % (the log: "Render scale: 99% -> 100% (live)"), the game's TAA, the port's limit
off, the Deck's own limiter, display 60 Hz. Data: D:\MediEvil-archive\research-data\deck-trace\ch-cheap.*,
ch-heavy.*. The GPU and CPU clocks were not recorded in these traces; no frame trace yet (the game was still
running when the traces were fetched).

Measured:

| | cheap view | heavy view |
|---|---|---|
| Frames a second (large GPU jobs completed) | 60.0 | 51.9 |
| The frame's one large GPU job, median (p5-p95) | 15.39 ms (15.04-16.18) | 19.10 ms (18.63-19.54) |
| GPU with a job on the hardware | 93.9 % | 99.8 % |
| GPU idle between jobs | 60 ms/s, median gap 0.56 ms | 1 ms/s |
| The large job waits for the GPU after hand-over, median | 0.04 ms | 7.11 ms |
| gamescope's GPU jobs | 64/s, 0.4 % of the time | 52/s, 0.2 % |
| The game's CPU time (of one logical CPU) | 371 % | 439 % |
| Each logical CPU busy | 53-56 % | 62-66 % |
| gow3:DrawRec run time | 483 ms/s (8.0 ms/frame) | 625 ms/s (12.0 ms/frame) |
| Main thread (medievil-runtim) | 579 ms/s | 711 ms/s |
| shadPS4:GpuComm | 308 ms/s | 376 ms/s |
| gow3:VkRecorder | 295 ms/s, 1,916 wake-ups/s | 359 ms/s, 2,363 wake-ups/s |
| gow3:DrawPrep0-2, each: run / runnable but preempted / waiting after wake-up | 79 / 32 / 19 ms/s | 126 / 47 / 42 ms/s |

- The game hands the GPU one large job per frame (plus about two small ones); the GPU works on it for the whole
  frame. In the cheap view that job is handed over about 2.3 ms after a vblank and ends about 1.2 ms after the next
  one: 15.4 ms of the 16.67 ms period.
- In the heavy view the GPU is the limit: one job follows the other without a gap, and each new job is already
  waiting about 7 ms when the GPU becomes free. Job completions come every 19.3 ms (p1 18.6, p99 19.9), all within
  one refresh period of each other.
- No thread of the game is on a core all the time (the busiest 71 %). Wake-up to running: median 4-8 us for every
  thread. The game's threads move between all eight logical CPUs (no thread stays on one); while a main thread
  runs, the other half of its physical core is busy 60-80 % of that time.
- Other processes use 68-72 % of one logical CPU: mangoapp 114-137 ms/s, Steam's controller thread 108-116 ms/s,
  Xwayland 60-77, gamescope-xwm 57-66, mangohud-amdgpu 35-37.

Inferred, not measured: (1) the cheap view already uses 92 % of the 60 Hz period on the GPU, so a view that costs
8 % more misses the refresh; this would explain "usage rises a lot with slight view changes". (2) 51.9 frames a
second on a 60 Hz display without variable refresh shows as uneven frame times. (3) CPU time per frame rose more
(DrawRec +50 %) than GPU time (+24 %); a lower CPU clock under the shared power limit would do that, and so would
more draws: needs the clocks (the APU trace) and the draw counts beside a trace.

Open: the GPU and CPU clocks during such a trace; what fills the GPU's large job (umr status bits, or the GPU
profiler in passes per frame); the frame trace from a run ended with the Quit row.

## The user's observations and the two questions (2026-12-19)

The user, on the Deck:
- The Deck's overlay has an "FPS" graph (what reaches the display: at a 60 FPS cap a frame that misses its window
  shows as a spike) and a "frametime" graph (how long each frame takes to make). The frametime graph can wobble
  while the display output stays steady, as long as the buffer keeps a frame ready.
- A manual GPU clock "chokes out the CPU": even in a heavy view where the automatic clock already reads about
  1600 MHz, locking it to 1600 MHz hurts performance.
- With a cap and neither CPU nor GPU as the limit, the frametime graph has long flat stretches with intermittent
  spikes. A spike does not always double a frame, but the state is delicate: if the spike or the frames around it
  take a little too long, one frame is shown for 33 ms.

The user's two questions: (1) the source of those spikes when capped with headroom (pace our threads or schedule
them ourselves?); (2) what GPU time goes to (volumetric fog is a big hit) and whether the GPU is saturated or
waiting.

From the ch-cheap trace (60 FPS, but only 8 % GPU headroom, so not the condition of question 1), per frame:
- Hand-over of the frame's GPU job: interval median 16.67 ms, sd 0.37, max 18.38; 12 of 899 came more than 1 ms
  late. In those frames the game's TaskGraph threads ran 10.4 ms against 7.1 ms and Wwise's AK::EventManager 7.9
  against 5.5; all game threads 71.5 ms of CPU against 61.7; other processes 12.6 against 11.3.
- The GPU job: 43 of 899 ran more than 0.8 ms over the median; those frames show no CPU difference (game 64.1
  against 61.8 ms, others equal). Its time drifts slowly (per-second median 15.1 to 15.9 ms; autocorrelation about
  +0.33 at lags 2-6), with no clock data to compare.

Next: a capped spot with headroom on both sides, with the system trace, the APU trace beside it (deck-trace.sh
starts it since 2026-12-19) and the frame trace (quit through the menu's Quit row).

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
- 2026-12-19: first system traces at Cemetery Hill (cheap and heavy view): the GPU is the limit in the heavy view
  (one 19.1 ms job per frame, 51.9 FPS), 15.4 of 16.67 ms used in the cheap view.
