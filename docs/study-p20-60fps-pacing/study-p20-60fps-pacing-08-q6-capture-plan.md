Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 08

## 8. Q6: capture plan (WPR + flip trace, aligned; the user's next session after the drive copy)

### 8.1 Rules for every run

- The user's go for each launch. One change per launch. Re-read `medievil.ini` before each (memory note) and back
  it up before any edit. Never Git Bash `sed -i` on it (CRLF).
- **Logging:** at 60 heavier logging is acceptable (the coordinator, this brief), but it must be *per-frame rows in
  the flip trace* (in memory, written at exit), not periodic `printf` lines.
  - Check the previous run log for repeating lines first.
  - Keep `GOW3_FRAME_STATS` off: it prints every 5 s.
  - The last log shows only "Save trace" and thread-creation repeats, which are not periodic.
- Static, high-headroom scene. Example: a light Graveyard spot, camera still, no input for 60 s, then the same 60 s
  with WPR. The frame-jitter-capture skill's "profiler-free stretch first" rule applies.
- No alt-tab during the measured part (skill). Close the NVIDIA overlay's graph or RTSS for at least one run (H5),
  otherwise keep them as they are and note which were open.
- Hotkey F8 (never F9 / F10). Traces to `D:\MediEvil-archive\research-data\wpr` through `wpr-session.ps1`. Flip
  traces in `user\logs\flip-traces\` (one file per start).
- The user writes down per run: the overlay's 1% / 0.1% lows (NVIDIA "avg" plus RTSS "cur" and lows; memory note),
  whether flicker is visible, and **the monitor OSD's refresh readout** (Alienware OSD > Display Info; does it read
  60, 120, 240, or change?).

### 8.2 Runs (phase A: current build, settings only)

Common settings: as in section 2. The cap is changed in game or in the launcher. `present_frame_trace=1`;
extra-env `GOW3_FLIP_TRACE_GPU_READY=1` (its thread is affordable at 60; at 237 it cost small overshoots, flip-trace
card).

| Run | Change from A1 | Purpose |
|---|---|---|
| **A1** | 60 cap, Reflex, VSync on, VRR on, HDR as played, tick 960 | the baseline: the problem itself |
| **A2** | 59 | H1: exact divisor. Better at 59 = H1. |
| **A3** | 60, `present_limiter=precise` (our limiter + hold, no Reflex pacing) | H2: does the problem follow the Reflex sleep? |
| A4 | 120, then A4b 119 | the known half-refresh case, measured the same way (reference for H1) |
| A5 | 237 | the high-cap reference ("measurable but invisible"). A 240 cap is a different mode: VSync rule D:1512 → limit 0 → Reflex interval 0, Fifo paces at the refresh. Run 240 only to see that VSync-ceiling path. |
| A6 (optional) | 61 | with A2: exact divisor (59 and 61 good) vs a low-rate band such as the LFC region (61 bad as well) |
| A7 (optional) | G-Sync off (NVCP, per app) at 60 | fixed 240 Hz reference: what a quantised path looks like in this data |
| A8 (optional) | HDR off at 60 | H1b: composed vs independent flip in HDR |
| A9 (optional) | `frames_queued=1` at 60 | H2 / H3: GPU work in flight during the sleep, and guest lead |

Order: A1, A2, A3 first (most diagnostic per launch), then A4 / A4b and A5. The optional runs depend on what
A1-A3 show.

### 8.3 What to record and read

**WPR**:
- Profile `research/tools/wpr-jitter.wprp!JitterGpu`: switches + ready events without stacks, 1 kHz sampled stacks,
  DPC / ISR, DxgKrnl keyword 0x277, disk / hard faults.
- **Proposed new profile `JitterPresent`** (file change, not made): JitterGpu plus
  - `Microsoft-Windows-DXGI` (present start / stop, the app side of the NVIDIA DXGI-layered Vulkan present);
  - `Microsoft-Windows-Win32k` (token / composition state: independent flip vs composed);
  - `Microsoft-Windows-Dwm-Core` (DWM frames, for a composed path);
  - DxgKrnl with the keywords PresentMon's own session enables. Take them from PresentMon's source
    (`PresentData/PresentMonTraceSession.cpp`, `EnableProviders`), not from memory: the flip, present-history,
    MMIO-flip and VSync-DPC events.
  - With these in the ETL, `PresentMon --etl_file <capture.etl>` rebuilds the per-present CSV offline: no second
    live session, and the display times come from the very same capture.
  - Until that profile is checked, run `research/tools/presentmon-capture.ps1 -Tag p20-<run> -Seconds 60` live
    beside WPR (separate ETW session; it needs one UAC prompt and takes focus, so click back into the game during
    its delay).
- Kernel flags `TIMER` and `CLOCKINT` (xperf names; check the WPR keyword names with `wpr -providers` /
  `xperf -providers K` before adding them):
  - the clock-interrupt rate per CPU gives the effective timer resolution (2,000/s = 0.5 ms);
  - timer set / expire events give requested vs actual wake times for the driver's `NtDelayExecution` and our
    high-resolution timers.
  - At 60 the cost is small; drop them if the ring fills too fast.
- A short WPR session (`wpr-capture.ps1 -Seconds 20`, file mode) is enough at 60, ~1,200 frames. Use the ring
  plus F8 if the user wants to save right after seeing a hitch.

**Flip trace** (existing rows):
- `submit` VO:371;
- `irq` D:1380;
- `queued` D:1432;
- `gpu_ready` P:1118 (opt-in);
- `release` D:382;
- `present_start` P:1064;
- `presented` D:394 (after `Present` returns, so it includes `vkQueuePresentKHR` and `free_frame`);
- `flipdone` D:1352;
- plus `start` / `wall` for exact ETW alignment (`etw_common.flip_to_etw`).

PresentMon's `--qpc_time` uses the same QPC as the trace's `start` row.

**Per-run reads** (tools: `flip_stages.py`, `flip_lows.py`, `flip_slow_stages.py`, `flip_plot.py`;
`etw_frame_threads.py`, `etw_long_waits.py`, `etw_timeline.py`):
1. Histograms, ms, 0.05 ms bins:
   - `present_start` Δ (our present cadence);
   - `presented` Δ;
   - PresentMon `MsBetweenPresents` (the same as present_start Δ if hooks add nothing);
   - **`MsBetweenDisplayChange`** (display cadence);
   - `MsUntilDisplayed`, `MsInPresentAPI`;
   - `PresentMode`, `SyncInterval`, `AllowsTearing`, `Dropped`.
   - Look for bimodality and for 4.167 ms multiples.
2. Sequence around the worst frames: each frame with Δ > 17.5 ms, with the 3 frames before and after it, per
   stage:
   - submit → irq → queued → release → present_start → presented;
   - Reflex sleep length = present_start − release − (acquire + submit; until phase B, take release → present_start
     as a whole);
   - the display change for the same present.
   - Is a long frame followed by a short one (a grid) or not (a minimum interval)?
3. WPR, per worst frame:
   - the NVIDIA driver thread (`nvoglv64.dll` stacks):
     - `NtDelayExecution` length (CSwitch wait reason, ready time);
     - yield-spin length;
     - when it readied the vblank thread;
   - the vblank thread's ready → run delay (`d` in `etw_frame_threads.py`);
   - DxgKrnl GPU packets: was the GPU busy at the planned wake?
   - the guest threads (submit, RHI, render, game, RHIFrameOffsetThread by wake pattern) in the 3 frames before.
4. The long-term pattern: a plot of present_start Δ and display Δ over the whole run. Bands recurring every N s =
   a beat (H1b); isolated hits = H2 / H3; a steady alternation = H1a.

### 8.4 Phase B: new instrumentation (described, not built; dev build or flip-trace build)

Each row is a `Gow3FlipTrace::Note` (24-byte row in memory, one global mutex, no I/O: flip-trace card). At 60 FPS
even ~2,000 rows a second are small. Rows keyed by `flip_arg` must use the frame's own tag (card invariant).
Vblank rows need a separate tag space (the vblank count) so `flip_stages.py` does not join them to frames.

| New row | Where | Answers |
|---|---|---|
| `acquire_in` / `acquire_out` | around `swapchain.AcquireNextImage()` P:873 | Fifo back-pressure before the sleep |
| `blit_submitted` | after `scheduler.Flush(info)`, P:1011 | the variable work between release and sleep |
| `sleep_in` / `sleep_out` | around `swapchain.LatencySleep()` P:1054-1056 | **the Reflex sleep itself**; today it is lumped into release → present_start |
| `present_end` | right after `presentKHR`, S:247 | `vkQueuePresentKHR` time apart from `free_frame` |
| `vblank` (tag = count) | D:1759 | when the guest's vblank events fire (expected: one right after each present, more only when the next frame is late) |
| `tick_req` / `tick_wake` | `PreciseWait` entry (requested slot) and exit, plus the timer's own wake before the spin; D:1444-1461 | requested vs actual for every precise wait: timer grid, spin length used, overshoot. Also covers the precise-limiter slot (D:1797) and `wait_slot` (D:1811) with a site id. |
| `slot` | the precise limiter: `next_flip` when computed (D:1717, 1805), with `hold_in` / `hold_out` around D:1797 | run A3: our slot vs the actual release |
| `latency_report` | every 32nd present, from the presenter thread outside `submit_mutex`: `vkGetLatencyTimingsNV` (up to 64 frames of history) | **the driver's own view per present ID**: sim, render-submit, present, driver, OS render queue and GPU render start / end. Tells whether the driver thinks the GPU is busy, and when GPU work ends relative to the sleep. Timestamps are in the driver's clock (µs; check the domain against QPC with one aligned pair). |
| `ev_wake` (guest thread id, ident) | `EqueueInternal::WaitForEvents` return for VideoOut idents 6 (flip) and 7 (vblank) | how the game's `RHIFrameOffsetThread` / submit threads follow our flips and vblanks (H3) |
| `vo_label_in` / `vo_label_out` | stage A's `WaitVoLabel` (liverpool.cpp:1849-1891) | the guest tail's wait for the previous present (section 3 step 2) |
| `frame_open` | stage A's first top-level graphics submission after a flip (as `Liverpool::OpenReflexFrame` on reflex-markers) | a per-frame "the game's GPU work started" time without enabling Reflex markers |
| start-up line | `Swapchain::Create` | image count, present mode, the low-latency parameters, HDR format; once (not periodic) |

What already exists versus new:
- Existing: `submit`, `irq`, `queued`, `gpu_ready`, `release`, `present_start`, `presented`, `flipdone`, `wall`.
  `reflex_wake` exists, but only with the sleep *after* the present (D:391-393), so it is never written in the
  default.
- `displayed` (`GOW3_DISPLAY_TRACE`) exists but is useless on NVIDIA: it returns at the present (display-trace
  card).
- Aggregated "guest event waits" exist in `GOW3_FRAME_STATS` (periodic, every 5 s: not for these runs).
- Everything in the table above is new.

Phase B runs: B1 = A1 with the new rows. B2 = the fix candidate for whichever hypothesis A1-A3 point to.

---
