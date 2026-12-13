---
name: gpu-profiling
description: Find which GPU work is slow, or grows in the slow frames, in MediEvil on Windows - the built-in timestamp profile (GOW3_GPU_PROFILE), Nsight Graphics GPU Trace and Nsight Systems through run-game.ps1, debug labels on our transfers / barriers / passes (GOW3_VK_HOST_MARKERS), WPR JitterGpu with the per-queue replay tools, and the flip trace / frame rows for picking the slow frames. Use for any GPU-side question (GPU-bound lows, per-pass cost, GPU idle gaps, drains, paging) before reaching for a toggle bisect.
---

# GPU profiling

Goal: for the slow frames, whether the GPU did more work (and which), waited for us, or waited on something else.
Cards (`C:\Users\Ty\MediEvil\kb\patches\tooling\`): `gpu-profiler-fixes.md`, `profiler-support.md`, `flip-trace.md`,
`frame-rows.md`, `wpr-capture.md`. Runs and findings: `kb\docs\plan-gpu-profiling.md` (Graveyard spot, 2026-12-05/06),
`study-p20-60fps-pacing.md` sections 19-25. What our CPU threads did in a slow frame: the frame-jitter-capture skill.

## Which tool for which question

| Question | Tool | Build |
|---|---|---|
| Which frames are slow, which stage is late | flip trace + `flip_slow_stages.py` (GPU column needs `GOW3_FLIP_TRACE_GPU_READY=1`), `flip_plot.py` | any |
| CPU-side counters of the slow frames (draws, uploads, waits, pass ends) | `GOW3_FRAME_ROWS` + `frame_rows.py` | dev |
| GPU executing longer, or idle waiting for our submission / a semaphore? | WPR JitterGpu + `etw_gpu_queue_frames.py` | any |
| Paging or another process on the GPU in the slow frames? | WPR JitterGpu + `etw_gpu_paging_frames.py`, `etw_gpu_packets.py` | any |
| GPU busy, SM / bandwidth metrics, idle gaps at the real frame rate | Nsight Systems `-NsysLight` + flip trace | any |
| Which pass / dispatch / transfer grows in the slow frames | `GOW3_GPU_PROFILE=1` (+ `GOW3_GPU_PROFILE_SLOW`) | dev |
| GPU time, drains (wait for idle), occupancy per range; what each labelled barrier / copy costs | Nsight Graphics GPU Trace `-Ngfx -Dev -Labels Host` | dev |
| GPU active per present | PresentMon (`capture-session.ps1` F6: `msGPUActive`, `msUntilRenderComplete`) | any |

## Rules

- Every launch needs the user's go. Nsight and WPR need an administrator PowerShell: the user runs the scripts
  (`powershell -ExecutionPolicy Bypass -Command "& '<script>' <args>"`; `-Command` when an argument is a hashtable).
  No builds or exports while the game runs.
- **Diagnostics keep per-frame data in memory and write it at exit; they do not print periodically.** The 5 s report
  blocks made 7-9 ms frames of their own (2026-12-12). The model is `gpu/shim/gow3_frame_rows.h`
  (`Gow3FrameRows::Create` / `CreateCompanion`: integer columns, one row per frame, written from the window-close
  exit, atexit and the crash handler, times since the flip trace's start). A new GPU-side diagnostic is such a table.
  `GOW3_GPU_PROFILE` still prints every 5 s: a run with it is not a run to judge pacing by.
- Every tool below changes what it measures (pass breaks, a single-threaded recorder, locked clocks, halved FPS);
  name it with the result and compare against a run without it.
- Dev-only switches are compiled out of the release exe (`GOW3_DEV_TOOLS`), which ignores them silently. Dev runs:
  `run-game.ps1 -Dev` (`out\medievil-runtime-dev.exe` through `GOW3_PROBE`) or the launcher's Development build;
  build it with `$env:GOW3_BUILD='dev'` (or `'both'`) before `build-clang64.sh` (the build-ab skill).
- Profiling runs through `run-game.ps1`: add `-NoStats` (otherwise it sets `GOW3_FRAME_STATS=1`: counters on hot
  paths). Launcher-only settings are not applied by the script. Its log: `kb\docs\data\<tag>.log`.

## 1. Pick the slow frames

- Flip trace: `present_frame_trace=1` in `medievil.ini` (or `GOW3_FLIP_TRACE=<file>`); run.py writes
  `user\logs\flip-traces\flip-trace-<date-time>.csv` at exit (a killed process writes nothing).
  `GOW3_FLIP_TRACE_GPU_READY=1` adds `gpu_ready` (a thread waits on each frame's ready semaphore), so GPU =
  `queued` -> `gpu_ready`; that thread cost small overshoots at 237 FPS: on for GPU questions, off for pacing runs.
- `py -3.14 research/tools/flip_slow_stages.py <trace.csv> <from_s>-<to_s> [ratio 1.25]`: per slow frame, each
  stage's excess over its local median (game, A, B+rec, GPU, present). `flip_plot.py` to look first.
- Frame rows (dev): `GOW3_FRAME_ROWS=<file>`, or the launcher's Diagnostics "Frame statistics" (run.py then sets
  `GOW3_FRAME_ROWS=user\logs\frame-stats\frame-stats-<date-time>.csv`); companions `-stageb.csv` (one row per game
  frame at stage B's flip) and `-hzb.csv`; the counters cost what `GOW3_FRAME_STATS=1` costs.
  `py -3.14 research/tools/frame_rows.py <file> [--by frame_us|stage_b_busy_us] [--from S --to S]`.
- ETW tools take ETW seconds: map flip-trace times through the trace's `wall` row (`etw_common.flip_to_etw`).

## 2. GOW3_GPU_PROFILE (dev build; `vk_gpu_profiler.cpp`)

`run-game.ps1 -Dev -NoStats -Env @{GOW3_GPU_PROFILE='1'; GOW3_GPU_PROFILE_SLOW='1.15'} -Tag gpuprof-<spot>`
(or the same in `extra-env.txt` with the Development build). A timestamp at each render pass start, dispatch,
image transfer and upscaler run; the time to the next one is charged to that label, barriers and copies in between
included. Labels: `pass WxH [formats] depth .. vs <hash> ps <hash>`, `dispatch cs <hash> (XxYxZ groups)`,
`<transfer> <format> WxH`, `(between submissions: GPU idle)` (its growth = stage B late), `copy shader HLE: ...`,
upscaler runs. Every 5 s the log gets `GPU profile: <ms>/frame over N frames` with the top 30 labels (ms and
segments per frame), then the slow scene parts (a profiled frame with >= 1 ms of GPU work, slow at
`GOW3_GPU_PROFILE_SLOW` x the median of the last 128; default 1.35, values strictly between 1 and 10) with the top
20 labels by growth (slow / other ms and segments). Found with it: N-19's GPU effect frames (+2.33 ms in 4K
RGBA16F translucency passes, which led to effects-resolution).

Limits (card gpu-profiler-fixes, study-p20 section 19):
- **Inconclusive when the GPU is saturated** (237 cap, 2026-11-28): results are read 4 frames later without
  waiting, and a frame is skipped while the oldest of the 4 query slices is unread, i.e. whenever the GPU is 3+
  frames behind. It profiled ~72 of ~214 scene frames a second and found no slow parts. Use it where the GPU keeps up
  (fights, effects at a lower cap); for the saturated case use WPR JitterGpu or Nsight.
- Each timestamp ends the open render pass (radv crashed on timestamps inside one): extra pass breaks, so GPU and CPU
  numbers are not the unprofiled frame's. 4,096 timestamps a frame; past that the rest goes to the last label.
- A "frame" is a display pass, not a flip; the card's Interactions note two `BeginFrame` calls per display pass in
  today's code (by reading, not run): check the frames counted against the frame rate before trusting per-frame ms.
- Periodic prints (5 s, `fflush`).

## 3. WPR JitterGpu and the per-queue replay (release build is fine)

Capture (the user, admin): `capture-session.ps1 -Gpu` (F8 saves the WPR ring, F6 a PresentMon recording) or
`wpr-session.ps1 -Gpu`. Profile `research\tools\wpr-jitter.wprp!JitterGpu`: Jitter plus the graphics kernel
(Microsoft-Windows-DxgKrnl, keywords 0x277, no stacks: presents, queue packets, video-memory work), disk I/O and hard
faults. Traces: `D:\MediEvil-archive\research-data\wpr\<tag>-<date-time>.etl`. The frame-jitter-capture skill's rules
hold (profiler-free stretch first, F8, nothing overwritten, flip trace on). Analysis (game closed; exports under
`D:\MediEvil-archive\research-data\wpr\exports\`, C: is nearly full):

```
cd research/tools
py -3.14 etw_export.py <etl> <from_s> <to_s> <out.csv>      # 1-4 s around the slow frames
py -3.14 etw_gpu_packets.py <out.csv> <from_s> <to_s>        # contexts by owner; "hardware queues": the top one is the game's main queue
py -3.14 etw_gpu_queue_frames.py <out.csv> <etl> <flip-trace.csv> <queue> <from_s> <to_s> [--slow 4.7] [--normal 4.4]
py -3.14 etw_gpu_paging_frames.py <out.csv> <etl> <flip-trace.csv> <from_s> <to_s> [--slow 4.7] [--normal 4.4]
```

- `etw_gpu_queue_frames.py`: per presented frame, the queue's `exec` / `idle_noqueue` (nothing queued: the CPU side
  was late) / `idle_wait:<object>` (blocked on a semaphore) ms, and the normal / slow means. Says "more GPU work" vs
  "a gap", not which pass. Needs hardware-accelerated GPU scheduling (HAGS). Example: issue
  `kb\issues\graveyard-static-jitter.md` (2026-12-12: the main queue executing 100%, slow frames +0.6 ms of work).
- `etw_gpu_paging_frames.py`: OS-scheduled DMA packets per frame (System's paging context, other processes).
- `etw_gpu_packets.py`: with HAGS the game's own queues have no DmaPacket Start / Stop, so their "running" is 0;
  its `types` column mis-reads wait / signal packets (it prints their SubmitSequence): use its queued counts and the
  hardware-queue line.
- The queues are not all ours: at 237 three lockstep contexts after the game frame were NVIDIA's DXGI present layer
  (study-p20 sections 19-20).

## 4. Nsight (`research\tools\run-game.ps1`; the user, admin PowerShell, the user's go)

```
powershell -ExecutionPolicy Bypass -Command "& 'C:\Users\Ty\MediEvil\medievil_2019_pc_port\research\tools\run-game.ps1' -NsysLight -NoStats -Tag nsysl-<spot>"
  ... -Nsys -Dev -Labels Host -NoStats -Tag nsys-<spot>
  ... -Ngfx -Dev -Labels Host -NoStats -Tag ngfx-<spot>
```

| Mode | What it shows | Limits |
|---|---|---|
| `-NsysLight` (`--trace=none`) | GPU metrics at 20 kHz (`--gpu-metrics-set=ad10x`: graphics engine busy, SMs active, SM issue, warps, DRAM, PCIe), GPU and CPU context switches, Reflex events, near the real frame rate. Pair with the flip trace (both QPC: the session's `systemClockNs`, the trace's `start` row). 2026-12-05: busy 98.4%, the slowest 1% were +8% GPU work of the same kind, no gaps | no per-pass view; F9 starts / stops a capture (system-wide hotkey of the script) |
| `-Nsys` | the above plus the Vulkan API trace and GPU workloads per submission | the API trace halved the frame rate (4 M `vkCmdBindPipeline` in 20 s, 2026-12-05): its frame timing says nothing about lows; command-buffer labels not recorded; sets `GOW3_SKIP_TOOL_INFO=1` (Nsight's layer crashed the boot) and `GOW3_REFLEX=0`; the WDDM trace stays off (it hung `nsys stop`, `nsys-bisect.ps1`) |
| `-Ngfx` (run.py `GOW3_NGFX=<dir>`) | GPU Trace, F11 in the game traces 5 frames: GPU time per labelled range, front-end "wait for idle" drains, SM occupancy, unit throughputs, real-time shader profiler | clocks locked (plan: base clock, ms longer than in game); the exports keep only ranges that contain work (pass start / end labels are in the trace, not the export); in the event table only the first frame's column is per frame; Reflex stays on; the game's log goes to `<dir>\game.log` (`GOW3_STDOUT_FILE`); leave `GOW3_FRAME_CAPTURE_KEY` unset (its frame analyzer also takes F11) |

Output: `C:\Users\Ty\MediEvil\research-data\nsys\<tag>-<n>.nsys-rep` (+ `.times.txt`), `...\ngfx\<tag>\` (junction
to D:). GPU Trace's defaults are `GOW3_NGFX_ARGS` = `--start-after-hotkey --limit-to-frames 5 --max-duration-ms 2000
--architecture Ada --metric-set-id 2 --real-time-shader-profiler --auto-export --keep-going` (a set value replaces all
of them; `GOW3_NGFX_CMD` = the ngfx.exe path). The GPU metric set and architecture are this PC's RTX 40 (Ada).
`ngfx-test.ps1` checks ngfx's command line without the game. Exports can be huge (a 17 GB sqlite): D:, delete after.

## 5. Debug labels (dev build; `-Labels`, which needs `-Dev`)

- `GOW3_VK_HOST_MARKERS=1` (`-Labels Host`): labels on the port's own work: buffer copies by kind (`buffer upload`,
  `buffer upload (precise CPU write)`, `buffer download`, `page table upload`, `guest DMA copy`, ...), image
  transfers, every barrier batch (`barriers: N image(s)[ + memory][ (ends a pass)] <file>:<line>`), render pass starts
  and ends (`pass start: ...`, `pass end: switch, <reason>` / `pass end: <file>:<line>`), host passes (FSR,
  post-processing, presenter) and each draw / dispatch (`gfx:<addr>:DrawIndex2`, ...).
- `GOW3_VK_MARKERS=1` (`-Labels Guest`): also the game's own markers. Many more ranges; each drains the draw pipe.
- Either one turns the draw pipe off (`Rasterizer::UseDrawPipe`) and every marker drains it: draws are recorded
  single-threaded, so CPU timing is not the game's; the GPU work per range is. Labels are for GPU Trace, not timing.
- Read in Nsight Graphics (GPU Trace); Nsight Systems' Vulkan trace does not record them. No card yet: the switches
  are described in plan-gpu-profiling.md "Built on this branch" (`vk_runtime.cpp`, `vk_scheduler.cpp`,
  `emulator_settings.h`).
- Counting pass ends / barrier breaks by cause without a GPU tool: `GOW3_PERF_DIAG=1` (card `tooling/perf-diag`).
  Its report prints only inside the 5 s frame-stats block (driver.cpp), which needs `GOW3_FRAME_STATS=1` and no frame
  rows: run.py adds `GOW3_FRAME_ROWS` whenever `GOW3_FRAME_STATS=1`, so also set `GOW3_FRAME_ROWS=0`. Periodic.
