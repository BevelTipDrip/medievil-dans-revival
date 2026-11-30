# Study P20: uneven frame pacing at a 60 FPS cap (Windows, NVIDIA, 240 Hz VRR QD-OLED)

2026-11-28. Static study: code and docs read only. Nothing built, launched, edited or committed. Branch checked out
in the repo: `physx-queries` (`ed284fb`); `reflex-markers` (`b778c59`) read with `git show` / `git diff`.
Work item: `C:\Users\Ty\MediEvil\medievil_2019_pc_port\research\docs\plan-work-queue.md` P20 (state "found").

Scope change from the user, mid-study: **question 5 (old flip traces at 60 / 120) is skipped.** The traces are too
old to help. **Question 6 is now a WPR + flip-trace capture plan** (frame-jitter-capture skill), mainly at a 60 cap,
with heavier instrumentation allowed. For reference only: no flip trace in `user/logs/flip-traces` was taken at a 60
cap. Every run log with a trace there shows Reflex intervals of 4219 us (237) or 8403 us (119).

Paths: D = `gpu/shadps4/core/libraries/videoout/driver.cpp`, VO = `.../videoout/video_out.cpp`,
P = `gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp`, S = `.../renderer_vulkan/vk_swapchain.cpp`,
GO = `scripts/graphics_options.py`. Line numbers are at `ed284fb`.

**Update 2026-11-28: the user's answers (section 12) move H1 to the bottom. The lows stay below 60 with tearing
allowed, so the frames are uneven before the display: H2 and H3 lead; run order A1, A3, A9, A5.**

Labels:
- **[code]**: read from the code.
- **[doc]**: from the repo's docs or cards, measured in earlier runs.
- **[ini]**: the user's current files.
- **[inf]**: my inference, not measured.
- **[ext]**: outside knowledge (Vulkan spec, Windows, UE4), not checked here.

---

## 1. Summary

**The chain at a 60 cap under the default Windows setup has one software clock** [code]: NVIDIA Reflex's
`minimumIntervalUs` = 16666 us.
- The port's limiter steps aside (`current_limit` returns 0, D:1517-1524).
- The 960 Hz tick never releases a frame. Reflex puts the loop on the immediate path, where a queued frame is taken
  within microseconds (D:1632, 1772-1808).
- The guest's pipeline is held to the present by the display-buffer label: frame N+1's tail cannot finish before
  frame N's present returns (CompleteFlip, D:1167-1169, 1353-1359).

So on our side, nothing can make a frame wait "one tick" or "one slot". A 12.5 / 20.8 ms pattern (frames on a
4.167 ms grid) cannot come from our tick under Reflex [code]. It has to come from one of:
- the display path (VRR at an exact divisor of 240 Hz, or a fixed 240 Hz grid);
- the driver's Reflex sleep;
- late frames from the guest.

**Ranked hypotheses** (section 9):
1. **H1, display path at an exact refresh divisor.**
   - 60 = 240 / 4, the same family as the confirmed "a cap at exactly half refresh flickers" (120 on this panel,
     T-F26 / T-F27).
   - The port has a rule that avoids refresh / 2 (Auto gives 119). Nothing avoids refresh / 4.
   - Two variants:
     - (a) VRR is engaged but the panel or driver misbehaves when the frame time is an exact multiple of the
       4.167 ms scanout;
     - (b) the presentation is not following VRR (composed, or a fixed 240 Hz grid). Then 16.666 ms frames
       quantise to 12.5 / 16.7 / 20.8 ms. The user's NVIDIA-overlay 1% low of ~50 FPS is 20 ms, about one 240 Hz
       refresh late (20.83 ms = 48 FPS).
   - Cheapest test: cap 59 (and 61) against 60.
2. **H2, the Reflex sleep is not exact at low caps.**
   - `lowLatencyMode = true` (S:128), and all our markers sit at the present (S:166, 237-240).
   - The driver's adaptive sleep was already found 0.8-1.0 ms long in the "PRESENT" slow-frame class at 237
     (study-sv-critical-path.md:394).
   - At 60 the GPU idles and downclocks, and with `frames_queued=2` it has work in flight during the sleep [inf].
   - Reflex is a *minimum* interval, so a late present is never caught up. The average then sits just under 60,
     which fits RTSS flipping between 59 and 60 [inf].
3. **H3, late or irregular guest frames, from the guest's view of time at 60** [inf].
   - The guest is told the display is 119.88 Hz (D:95-99).
   - With the present inline, no vblank events fire during the ~16 ms Reflex sleep. The guest sees one vblank
     event per frame, sometimes two (D:1741-1763 run only between flips).
   - The game's `RHIFrameOffsetThread` waits on flip and vblank events (plan-linux-deck.md:816, 835).
4. **H4, timer and scheduling granularity.**
   - It can add up to ~0.5 ms of jitter at most. It cannot make 20 ms frames on its own [code + doc].
5. **H5, hooks in the present** (the RTSS Vulkan layer, the NVIDIA overlay) [inf]: low.

**Capture plan** (section 8): first, settings-only runs with the current build:
- 60 (baseline), 59, 60 with the Precise limiter, 120 / 119, 237;
- optional: 61, G-Sync off, HDR off.

Each run: flip trace + `GOW3_FLIP_TRACE_GPU_READY=1` + WPR. Use `JitterGpu` with DxgKrnl, ideally extended with the
DXGI / Win32k / DWM providers so PresentMon can rebuild display times offline from the ETL; else PresentMon live
beside it. Then a second phase with new trace rows (described in section 8.4, not built):
- Reflex sleep in / out;
- acquire;
- `vkQueuePresentKHR` end;
- vblank events;
- guest event-wait wakes;
- the driver's own per-frame report (`vkGetLatencyTimingsNV`);
- precise-limiter waits with requested vs actual times.

**Data analysed:** none. Question 5 was dropped by the user.

---

## 2. The configuration actually in force

`medievil.ini` [ini] (read only; it changes between runs, so re-read it before any launch):

| Key (line) | Value | Effect |
|---|---|---|
| `vsync` (44) | 1 | Fifo (run log: "Swapchain: VSync on (Fifo)") |
| `fps_limit` (45) | **237 now**; the user switches to 60 in game | the last run started at 16666 us, then 8403 / 8333 / 7092 / 4219 us |
| `frames_queued` (51) | **2** (default 1) | stage B waits for the flip two back (P:704-716) |
| `engine_fps` (53), `present_no_frame_caps` (71) | 240, 1 | UE4 bound 1000: no engine cap |
| `present_inline` (72) | 1 | present on the vblank thread (`GOW3_PRESENT_THREAD=0`) |
| `present_precise_tick` (75) | **0 now** (default 1) | the 23:55 run log still says "precise vblank tick (spin 700 us)", so it changed after that run (ini saved 23:57) |
| `present_tick_hz` (78) | 960 | the guest is told 119.88 Hz (D:95-99) |
| `present_mode` (79) | auto | follows `vsync` |
| `present_limiter` (81) | reflex | `GOW3_REFLEX=1`, `GOW3_REFLEX_SLEEP_BEFORE_PRESENT=1`, `GOW3_PRECISE_LIMIT=1`, `GOW3_LIMIT_HOLD=1`, `GOW3_PRESENT_PRIORITY=1` (GO:661-666) |
| `display_vrr` (82) | 1 | auto limits use the VRR offsets |
| `hdr_output` (197) | 1 | HDR10 swapchain (A2B10G10R10 / ST2084), guest in PQ |
| `deck_*` (122-131) | all 1 | 7 apply on Windows (memory: the tested baseline) |
| `present_precise_limit` (73) | 1 | legacy key, not in `PRESENT_FLAGS`, ignored [code GO:654-658] |

`extra-env.txt` [ini]: every line is commented out. Player defaults, no extra switches.

Last run log (`run-20261127-235501`) [doc]:
- "1 ms timer resolution" (compat_win.c:123-127);
- "condition variable timeouts to 100 ns, timer resolution 0.50 ms" (runtime_mutex.c:572-583);
- "vblank thread priority time-critical, MMCSS Games (high)";
- "NVIDIA Reflex (VK_NV_low_latency2) enabled";
- the guest registers **2 display buffers**;
- implicit layers installed: VK_LAYER_RTSS, NV present, Steam, OBS and others (whether each is active depends on
  its own enable rules).

**Ask the user:**
- Is precise tick off on purpose for the next session?
- Which overlay shows the 1% lows and the jittery graph? The NVIDIA overlay and RTSS measure different things (see
  8.3).

---

## 3. Q1: from "the game finished a frame" to `vkQueuePresentKHR` at a 60 cap

| # | Step | Code | Thread | Clock that decides it |
|---|---|---|---|---|
| 1 | Game / render / RHI threads build frame N+1. The guest submit thread waits for our frame EOP (ident 64). | guest; study-sv-critical-path.md 1.2 | guest | the game's own work; throttled by the steps below [doc] |
| 2 | Stage A reaches the frame's tail, a `WAIT_REG_MEM` on the display-buffer label. With 2 buffers this is met only after `CompleteFlip(N)`, i.e. after N's present. | liverpool.cpp:1849-1891 (study-early-display-release.md table) | stage A | **N's present** (back-pressure) [doc] |
| 3 | The flip packet: stage B → `SubmitFlip` → `SubmitFlipInternal` → `PrepareFrame` (copy into a presenter frame; with `frames_queued=2`, wait for flip N-1's GPU tick) → `queued` | D:1378-1439; P:692-716 | stage B (IRQ) | GPU progress of the frame two back [code] |
| 4 | The vblank thread is blocked in `request_cv.wait_until(tick_deadline)`. The notify wakes it. `next_flip` never holds a frame back under Reflex: `frame_period` is 0, so `next_flip = now`. `receive_request` → `Flip` | D:1772-1808 (1805: `max(next_flip + 0, now - 0)`) | vblank thread, TIME_CRITICAL + MMCSS (D:107-142) | none: immediate [code] |
| 5 | `Flip` → `release` row → `RunPresenter` inline → `Present` | D:379-395, 144-147 | vblank thread | - |
| 6 | `Present`: `UpdateVsync` (no-op unless the setting changed, S:358-368), acquire (Fifo, 3 images: S:385), blit / overlay, submit waiting on the frame's ready semaphore | P:868-1011 | vblank thread | swapchain image availability (not binding at 60 with VRR) [inf] |
| 7 | **Reflex sleep**: `vkLatencySleepNV` + `vkWaitSemaphores` (100 ms timeout), then a SIMULATION_START marker | P:1054-1056; S:145-168 | vblank thread; NVIDIA's driver thread does the timing: `NtDelayExecution`, then ~0.7 ms of `NtYieldExecution` spinning, then signals (ETW, study-sv-critical-path.md:104-106, 95) | **Reflex `minimumIntervalUs` = 16666** (S:123-135; set from D:1517-1522) |
| 8 | `submit_mutex`, `present_start` row, markers SIM_END / RS_START / RS_END / PRESENT_START, `vkQueuePresentKHR`, PRESENT_END | P:1058-1068; S:219-266 | vblank thread | Fifo + VRR: the display [ext] |
| 9 | `presented` row; `CompleteFlip(N+1)`: flip event, label of N's buffer back to 0, `flipdone` | D:394, 1167-1169, 1323-1360 | vblank thread | → back to step 2 for N+2 |
| 10 | The inner loop finds the queue empty. `tick_deadline` is long past (taken before the sleep, D:1665), so it breaks. `wait_slot` (past) and the top-of-loop tick wait return at once. **One guest vblank event and `vblank_status.count++`** (D:1741-1763). Then the next 1.04 ms window for N+2. | D:1775-1777, 1810-1811, 1646-1665 | vblank thread | 960 Hz tick, but only between flips |

**How many clocks decide when a frame leaves?** [code]

- **Software: one.** Reflex's interval. `current_limit` zeroes our limit while Reflex paces (D:1517-1524), so the
  precise slots (`next_flip`), the hold and one-clock never run. The tick gates nothing on the immediate path. Our
  limiter therefore cannot beat against Reflex at 60.
- **Hardware / driver: the display.** With VRR the panel should follow each present. Without it (composed, or VRR
  not engaged), there is a fixed 240 Hz grid. Then two clocks exist: Reflex's interval (16.666 ms, truncated from
  16.667: 60.0024 FPS) and 4 refreshes of the panel (16.667 ms at exactly 240.00 Hz, slightly more or less on a real
  mode). They beat slowly. Every crossing gives a band of 20.8 / 12.5 ms pairs, the T-V120 "waves" at 60 instead of
  120 (study-vrr-present-pacing.md Summary 1) [inf].
- **Guest-visible clocks** (vblank count, flip events) pace the *game's content timing*, not the presents. They are
  driven by our presents: one vblank event right after each present, plus one per 1.04 ms of waiting for the next
  frame. The guest believes the display is 119.88 Hz and sees ~60-120 vblanks a second [code + inf].
- **"A frame missing its slot by a few us and waiting a whole tick / slot":** impossible on our side under Reflex.
  - There is no slot: `next_flip = now`.
  - A frame queued during the top-of-loop work (vblank events, a few us) is taken in the same pass.
  - The only thing that can make the present late is the driver sleep or the present call [code].
  - Without Reflex it *is* possible with the Standard limiter: half-tick slack plus `sleep_until`, D:1543-1544,
    1799. With the Precise limiter it is not: 0.1 ms slack plus a 0.7 ms spin, D:1797.

---

## 4. Q2: where a frame could come out one tick early or late; "tick = cap" at 60

**Under Reflex (the default): nowhere in our code** [code].
- The `release` happens microseconds after `queued` (D:1775-1806).
- The hand-off from release to present is inline: no swap-thread queue, no `if_idle` skip (D:144-147).
- 12.5 / 20.8 ms pairs are 16.67 ± 4.167 ms: one *display* refresh, not one of our ticks (1.04 ms at 960 Hz).
- A tick-quantised error at 960 Hz would show as ±1.04 ms, which matches nothing reported.
- So the alternating pattern points away from the tick [inf].

**Where it could happen in other modes** [code]:
- Standard limiter (Deck preset; `present_limiter=standard`): slots count as reached within half a tick
  (`slot_slack`, D:1543-1544), and `sleep_until` overshoots ~1 ms on Windows (comment D:1811) [inf].
- Precise limiter (`present_limiter=precise`, or the fallback without `VK_NV_low_latency2`):
  - a frame whose slot is past `tick_deadline` either breaks to the next tick (frame waits one tick: D:1789-1790)
    or, with `GOW3_LIMIT_HOLD=1` (set by the preset), holds the thread until the slot (D:1789, 1797);
  - the hold path is exact to the 0.7 ms spin;
  - `next_flip = max(next_flip + period, now - period)` (D:1805) catches up after a late frame (a grid, unlike
    Reflex's minimum interval).
- Uncapped tick pacing (no limit, no Reflex, non-immediate path):
  - each tick releases at most one frame (D:1707-1739);
  - a frame queued just after a tick waits for the next one. That is the classic one-tick-late case; it bounds
    lateness to one tick.

**"tick = cap" at 60 exactly** [code]:
- Without Reflex (Precise / Standard limiter, `present_tick_hz=60`, cap 60):
  - `limit >= vblank_hz` gives 0 (D:1508), so `frame_limit = 0` and `immediate_flips = false` (D:1632, 1639);
  - the tick alone releases one frame per tick (D:1695 `flip_slot = !frame_limit`, D:1707-1738), timed by
    `PreciseWait(next_tick, 700 us)` when the precise tick is on (D:1659-1661: here the precise wait really waits);
  - the guest sees a 59.94 Hz display (tick < 120: D:97 not taken; default refresh);
  - this is the "tick = cap" mode T-P120 found best at 120.
- **With Reflex and a tick at the cap, the cap disappears.**
  - `limit >= vblank_hz` → 0 → Reflex interval 0 (D:1517-1522).
  - But `immediate_flips` stays true because `reflex` is true (D:1632, 1639).
  - Frames go to the driver as soon as they are queued, with no interval: uncapped, apart from VSync / Fifo at the
    refresh and whatever the guest's vblank waits do.
  - **Found: tick = cap is not a valid combination with the Reflex limiter.** The launcher does not prevent it.
    Not reported by the user; noted for the launcher / docs.
- At the default 960 Hz tick with a 60 cap under Reflex, the tick has no pacing role. Its only effect is the guest's
  vblank events and the vblank thread's own CPU work (the tick wait is a no-op on the immediate path: card
  precise-tick, Invariants; D:1660-1665 with 1810-1811) [code].

---

## 5. Q3: timers, waits, their overshoot, and the spins

Process-wide setup [code + doc]:
- `timeBeginPeriod(1)` (compat_win.c:123-127).
- `NtSetTimerResolution(5000)`, 0.5 ms, at the first guest timed wait (runtime_mutex.c:572-583); the log confirms
  0.50 ms.
- Power throttling off, timer-resolution ignoring off (compat_win.c:129-137).

| Wait | Where | Mechanism | Worst-case overshoot | Covered? | On the 60-cap Reflex path? |
|---|---|---|---|---|---|
| Precise tick | D:1660 → `PreciseWait` D:1444-1461 | `CreateWaitableTimerExW(HIGH_RESOLUTION)` to slot − 700 us, then `_mm_pause` spin | the timer wakes on a ~0.5 ms grid (D:1441-1443, T-L5 run 3) [doc]; plus scheduling | yes (700 > 500) | no: slot already passed (precise-tick card) [code] |
| End-of-tick wait | D:1811 `wait_slot(tick_deadline)` | same, 100 us spin (D:1172-1173, 1545) | up to ~0.4 ms late | **no** (100 < 500) | only between flips; delays the next vblank event by ≤ 0.4 ms; never a present [code] |
| AccurateTimer (precise tick off: the user's ini now) | D:1663 `timer.Start()`; common/thread.cpp:230-243, 110-126 | plain `CreateWaitableTimer` | 0.5-1 ms | - | never sleeps on the immediate path: `End()` is not called, so `total_wait` never goes positive [code] |
| Request wait | D:1775 `request_cv.wait_until(tick_deadline)` | libc++ `condition_variable` | notify: immediate; timeout: ms-rounded `SleepConditionVariableSRW` on MinGW libc++ [inf, not checked in this toolchain] | n/a | the wake is by notify, so no pacing effect [code] |
| Slot wait, Precise limiter | D:1797 | `PreciseWait(next_flip, 700 us)` | as the tick | yes | no (Reflex) |
| Standard limiter | D:1799, 1813 | `sleep_until` | ~1 ms+ (D:1811 comment) | no | no |
| **Reflex sleep** | S:160-165 | the driver thread: `NtDelayExecution` then ~0.7 ms `NtYieldExecution` spin; our thread in `vkWaitSemaphores` | `NtDelayExecution` at 0.5 ms resolution: ≤ 0.5 ms, covered by the 0.7 ms spin [doc + inf]; the 0.8-1.0 ms late sleeps at 237 are the driver's choice, not timer overshoot [doc] | probably | **yes: the only timed wait on the path** |
| Present-side waits | P:1024-1050 | high-res timer + 700 us spin, last 0.5 ms under `submit_mutex` | - | yes | no (off) |
| Guest timed waits | runtime_mutex.c:556-600; `compat_sleep_ns` compat_win.c:139+ | `RtlWaitOnAddress` (100 ns units) + 0.5 ms resolution; high-res timer for sleeps | ≤ ~0.5 ms | `GOW3_COND_SPIN_US` default 0 | content timing only (the game thread polls the render thread with 0-1 ms waits, comment runtime_mutex.c:556-560) |

**Conclusion** [code + inf]: on the present path at 60 the only timer that matters is inside the NVIDIA driver.
Its granularity (0.5 ms, set by this process) is below its spin. Timer overshoot can explain sub-ms jitter, not
20 ms frames.

What would break this [inf]: our process losing the 0.5 / 1 ms timer resolution. Windows 11 drops a hidden or
occluded process's request unless throttling is opted out, which the port does. If it were lost, the driver's
`NtDelayExecution` would round to 15.6 ms. That would be catastrophic, not subtle. The WPR `CLOCKINT` count shows
it directly (section 8).

---

## 6. Q4: what Reflex does at 60 here; would the reflex-markers branch change it?

**At a 60 cap Reflex owns the cap alone** [code]:
- `current_limit` → `SetLatencyInterval(16666)` on the presenter thread (D:1517-1522), then returns 0.
- `ApplyLatencyMode` sets `lowLatencyMode = true`, `lowLatencyBoost = false`, `minimumIntervalUs = 16666`
  (S:123-135), and again on every swapchain recreate (S:115).
- Nothing of ours stacks on it:
  - the precise limiter is inert (`frame_limit` 0);
  - the hold is inert;
  - the tick does not gate (section 4).
- The Precise preset's `GOW3_PRESENT_PRIORITY` still makes the vblank thread TIME_CRITICAL + MMCSS (D:1468,
  107-142).
- The upstream VSync rule (D:1512-1514) is not hit at 240 Hz (61 < 240).

**What the driver sees** [code]:
- All six markers come within microseconds: SIMULATION_START right after the sleep (S:166), then SIM_END,
  RENDERSUBMIT_START/END and PRESENT_START just before `vkQueuePresentKHR` (S:237-240).
- The frame's real CPU and GPU work happened *before* SIMULATION_START: during the previous sleep, and in the tail
  after the previous present.
- So in low-latency mode the driver sees ~0 ms of simulation and render submit, plus GPU work it cannot attribute.
  The present IDs (S:227) are plain counters.

**Spec** [ext, Vulkan `VkLatencySleepModeInfoNV`]: `minimumIntervalUs` is enforced by `vkLatencySleepNV` between
`vkQueuePresentKHR` calls *also when `lowLatencyMode` is false*. That allows a pure interval limiter without the
adaptive "sleep until the GPU queue drains" behaviour.

**Implications** [inf]:
- It is a minimum interval from the previous present, not a fixed grid. A present that comes 1 ms late is not made
  up: the next is due 16.666 ms after the late one. Steady small lateness lowers the average below 60.0, which RTSS
  rounding shows as 59 / 60. Large single misses show as long frames without a short "catch-up" frame after them.
  - That is a testable signature that separates H2 from H1b: on a fixed display grid, a long frame is followed by a
    short one (12.5 after 20.8).
- In low-latency mode the driver may lengthen the sleep when it believes the GPU is busy. At 60 the GPU downclocks
  (P-states), and with `frames_queued=2` plus the label coupling, frame N+1's scene work runs on the GPU *during*
  frame N's sleep. Where that work ends relative to the planned wake decides whether the driver extends the sleep.
  That can vary frame to frame.
  - Supporting evidence from 237: the PRESENT class of slow frames, 88% of them, was "Reflex sleeping 0.8-1.0 ms
    longer" (study-sv-critical-path.md:394).

**The reflex-markers branch (R1, `b778c59`, tabled)** [code + doc]:
- What it does (card present/reflex-markers-r1.md on that branch):
  - stage A opens a frame at its first graphics submission (RENDERSUBMIT_START), RENDERSUBMIT_END at `queued`;
  - the frame's ID becomes its present ID;
  - every `vkQueueSubmit` carries `VkLatencySubmissionPresentIdNV`;
  - mode 2 also moves SIMULATION_START / END to stage A.
- What it does not change: **the sleep stays right before the present** (diff P:1063-1066,
  S:`LatencySleep(next_id)`) and `lowLatencyMode` stays true.
- Tested only at 237 in the Sleeping Village, for wall-swing spikes: no gain. "Frames arrive late from the game
  thread, which markers cannot change."
- At 60 it would give the driver a correct GPU attribution. That could make the adaptive sleep *more* stable, if
  H2 holds and the instability comes from misattributed GPU work, or longer (it now sees ~4 ms of CPU + GPU per
  frame and may start "simulation" earlier, which it cannot, because our sleep is after the work) [inf].
- It does not change the cadence model (minimum interval before the present). Worth one A/B at 60 **only after**
  the capture shows H2, and after the cheaper `lowLatencyMode=false` A/B (section 9, H2 fix a).

---

## 7. Q5: skipped (user's decision)

Old flip traces at 60 / 120 are out of date. None was analysed.

---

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

## 9. Q7: ranked hypotheses

### H1: display path at an exact divisor of the refresh (60 = 240 / 4)

**Evidence:**
- [doc] On this panel, a cap of exactly 120 (= 240 / 2) flickered with any limiter, RTSS included, and 119 did not
  (T-F19, T-F26 / T-F27; vrr-auto-limits card). The mechanism was never measured on the display side.
- [code] The port avoids only refresh / 2: Auto "below half refresh" = refresh / 2 − 1 with VRR
  (`Gow3Graphics::ResolveFpsLimit`). A fixed 60 from the list is used as is.
- [user] At 144 / 237 (not divisors) the variance is small; at 60 it is "severe". 1% lows ~50 FPS (20 ms) are
  about 16.67 + 4.17 = 20.83 ms, one refresh late. Long/short alternation is the 12.5 / 20.8 shape of a 4.167 ms
  grid.

Two variants:
- **H1a: VRR engaged, panel or driver mode change near exact multiples** [inf]. For example LFC-style repeat
  scans, or the controller switching between a variable and a fixed mode at a rate equal to a supported refresh
  divisor. A frame that arrives while a repeat scan is under way must wait for that scan (≤ 4.167 ms).
- **H1b: VRR not engaged for this swapchain** (composed: flip through DWM, e.g. HDR, overlays or window state), or
  Fifo on a fixed grid [inf]. Then Reflex's 16.666 ms against a 4 × refresh period gives a slow beat with bands of
  20.8 / 12.5 pairs (the T-V120 waves at 60).

**What the data would show if true:**
- Our side is flat: `present_start` Δ unimodal at 16.666 ± ~0.01 ms (release → present_start absorbing the
  variation), `MsBetweenPresents` the same.
- **Only the display side is bad**:
  - H1b: `MsBetweenDisplayChange` in 4.167 ms multiples (12.5 / 16.7 / 20.8), `MsUntilDisplayed` varying by up to
    4.17 ms, `PresentMode` "Composed: Flip" (or independent flip with a fixed grid when G-Sync is not engaged);
    DxgKrnl VSync / flip events on a strict 4.167 ms grid; bands recurring with a period of
    ≈ 4.167 ms / |16.666 − 4 × refresh period| frames.
  - H1a: display changes continuous (VRR) and mostly 16.67, with isolated +4.17 ms; or display times look fine and
    the problem is visible only on the panel (flicker, OSD refresh changing). The PC cannot see panel-internal
    repeats.
- A2 (59) and A6 (61) clearly better than A1; A4 (120) bad and A4b (119) good, as before.
- G-Sync off (A7) shows the clean fixed-grid pattern for comparison.

**Candidate fix (not built):**
- Generalise the auto rule: with `display_vrr=1`, move a fixed cap that lands within ~0.5% of refresh / n (n = 2, 3,
  4, ...) to refresh / n − 1 (60 → 59, 80 → 79, 120 → 119 at 240 Hz), or relabel the list entries.
- For H1b: find why the swapchain is composed (HDR on, overlay, window covering) from PresentMon's `PresentMode` and
  fix that instead.

### H2: Reflex's adaptive sleep is uneven at a low cap

**Evidence:**
- [code] `lowLatencyMode = true` (S:128).
- [code] Markers all at the present (S:166, 237-240): the driver sees no CPU work and unattributed GPU work.
- [code] The sleep is the only timed wait on the path.
- [doc] At 237 the driver's sleep ran 0.8-1.0 ms long in 88% of slow frames (study-sv-critical-path.md:394).
- [code + inf] `frames_queued=2` plus the label coupling: frame N+1's scene runs on the GPU during N's sleep, and
  the GPU downclocks at 60. Reflex enforces a minimum interval with no catch-up, so lateness accumulates into an
  average below 60 (RTSS 59 / 60).

**What the data would show if true:**
- `present_start` Δ is *itself* spread or bimodal (e.g. 16.67 plus 17.5-20 ms).
- The release → present_start (phase B: `sleep_in` → `sleep_out`) length varies, and long sleeps line up with GPU
  packets still running at the planned wake (DxgKrnl), or with `latency_report` GPU-render-end late.
- A long frame is *not* followed by a short one.
- WPR: the NVIDIA driver thread's `NtDelayExecution` is longer on those frames (its choice), not a late timer
  (`TIMER` events: requested ≈ actual).
- A3 (Precise limiter) is flat at 16.667 (its grid catches up), while the display follows.

**Candidate fixes (not built):**
- (a) A switch for `lowLatencyMode = false` with `minimumIntervalUs` kept (S:127-131). The spec keeps the interval
  enforced. Cheapest, one line behind an environment switch.
- (b) The Precise limiter at caps ≤ ~90 FPS with Reflex kept for high caps.
- (c) `lowLatencyBoost = true`, or NVCP "Prefer maximum performance" for an A/B of the downclock part.
- (d) Only then R1 (`reflex-markers`) at 60.

### H3: the guest's timing at 60 (vblank silence during the inline sleep, 119.88 Hz assumption) makes frames late or irregular

**Evidence:**
- [code] D:95-99: the guest is told 119.88 Hz for any tick ≥ 120.
- [code] With `present_inline=1` the Reflex sleep runs on the vblank thread (P:1054 inside `Flip`). The vblank
  events (D:1741-1763) fire only after the inner loop breaks. At 60 that is one event per ~16.7 ms, or two when the
  next frame takes longer than 1.04 ms to queue. The guest's vblanks per frame therefore alternate 1 / 2 with tiny
  timing differences.
- [doc] `RHIFrameOffsetThread` waits on idents 6 and 7 every frame (plan-linux-deck.md:816, 835). The game thread
  polls the render thread with 0-1 ms timed waits (runtime_mutex.c:556-560).
- [ext] UE4 PS4's frame-offset thread kicks the game thread relative to flip / vblank times when `r.GTSyncType` uses
  it. Whether this build uses it is not checked; notes-ue4-cvars-framedsc.md lists `r.GTSyncType=1` only as an
  untested candidate, so the build's value is unknown.
- At 237 the sleeps are ~3 ms, so the effect would scale with the cap [inf].

**What the data would show if true:**
- Slow frames have `queued` late relative to the previous present (present_start of N+1 minus present_end of N ≈
  queued-to-present only; release → present_start ≈ 0 on the slow frame, as R1 saw at 237).
- In WPR: the guest submit / RHI / game threads busy or waiting on timers in the frames before, and `ev_wake`
  (phase B) showing the frame-offset thread's wakes tied to the 1 / 2 vblank pattern.
- A3 would show the same lateness (it is upstream of the limiter).

**Candidate fixes (not built):**
- Keep guest vblank events on a steady clock while the present sleeps. For example, run the sleep and present on
  the swap thread but move `CompleteFlip` into the swap lambda after `Present`. Today the swap thread completes the
  flip *before* the present (study-early-display-release.md section 3), which would change the coupling.
- Or report the display refresh as the cap's multiple.
- Or test `r.GTSyncType` (UE4 cvars tool) once the data names that thread.

### H4: timer / scheduling granularity

**Evidence:**
- [code + doc] Section 5: on the path only the driver's `NtDelayExecution` (0.5 ms resolution, ~0.7 ms yield spin)
  and our TIME_CRITICAL wake from `vkWaitSemaphores`.
- [code] Off the path: `wait_slot` with a 100 us spin (≤ 0.4 ms late vblank events).

**What the data would show if true:**
- `CLOCKINT` below 2,000 / s on some runs (resolution lost).
- `TIMER` expiries late by > 0.7 ms for the driver thread.
- The vblank thread readied but not running (`d` > 0.1 ms) at its wake.
- Jitter of 0.1-1 ms, never 4 ms.

**Candidate fix:** none expected. If seen: keep the resolution request alive (re-request it on focus changes),
or run a longer driver-side spin (no knob; would need lowLatencyBoost / power plan).

### H5: hooks in the present (RTSS layer, NVIDIA overlay, other implicit layers)

**Evidence:**
- [doc] The run log lists `VK_LAYER_RTSS` among the installed implicit layers.
- [doc] T-F13: two limiters at one rate fight (RTSS's limiter on top of ours).

**What the data would show if true:** `MsInPresentAPI` or present_start → present_end variable, and the problem
gone in a run with RTSS closed and the NVIDIA overlay off.

**Fix:** RTSS limiter off, or close RTSS while judging. T-F27 was confirmed in a second run with RTSS's limiter
off; the user's current RTSS state is not known.

### Ranking rationale

- H1 has a confirmed sibling (refresh / 2) on the same panel. It matches the 20.8 ms = one-refresh shape of the
  symptom, and costs one setting to test (59).
- H2 has a measured sibling at 237 and is the only timed wait on our path. A3 separates it from H1 in one launch.
- H3 is plausible but needs phase B rows to see.
- H4 / H5 are cheap to exclude in the same data.

---

## 10. Other findings on the way (found, not acted on)

- **Found:** tick = cap combined with the Reflex limiter removes the cap (section 4: Reflex interval 0 but
  `immediate_flips` stays true, D:1508, 1517-1524, 1632). The "tick = cap" rule from T-P120 holds only for the
  Precise / Standard limiters.
- **Found:** `present_precise_tick` changed between the user's last run (23:55: on) and the ini saved at 23:57
  (off). Check with the user before the next session which they want.
- **Found:** `frames_queued=2` in the user's ini (default 1). It is part of the tested state for the user, but it
  changes how much GPU work is in flight during the Reflex sleep (H2). Keep it fixed across A1-A8, and test it
  alone in A9.
- **Found:** `present_precise_limit=1` (ini line 73) is a dead key (not in `PRESENT_FLAGS`).

## 11. Questions for the user before the session

1. Which overlay showed the 1% low of ~50 and the jittery graph (NVIDIA or RTSS)? Was RTSS's limiter off?
2. What does the monitor OSD's refresh readout say at 60 (steady 60, 120, 240, jumping)?
3. Precise tick on or off for the session (the ini says off since 23:57)?
4. HDR on as played? (Then A8 is the HDR-off check.)
5. OK to use the larger WPR profile (DXGI / Win32k / DWM providers added, a new profile in `wpr-jitter.wprp`) or
   PresentMon live beside WPR?

## 12. The user's answers (2026-11-28) and the new ranking

1. RTSS's limiter is off. RTSS's 0.1% low is averaged over a long window. The NVIDIA overlay's 1% low swings
   between ~50 and ~56 FPS at a 60 cap, and that matches the judder and flicker on screen (the user trusts it over
   RTSS).
2. The monitor's OSD shows the frame rate it is given (VRR follows the game), so it can't show a grid.
3. Precise tick: usually off; it was tried on for this problem and didn't help. Off for the session.
4. PresentMon live beside WPR.
5. **The 1% lows stay below 60 with tearing allowed** (no VSync, no display grid), and the earlier 120 flicker
   happened only with the monitor set to 120 Hz and a 120 cap, never with a 120 cap at 240 Hz.

So the uneven frames already exist when the presents leave the port: **H1 (display divisor) is now last** (A2 / A6 /
A7 / A8 dropped from the first session). **H2 (Reflex sleep) and H3 (the game's own frame timing) lead.**
Reflex keeps pacing with tearing too, so both remain possible. They split on A3: if the Precise limiter at 60 is
flat, it is Reflex (H2). If it shows the same lows, the frames come late from the game or stage B (H3), and the
WPR stacks of the late frames say where.

Session order (one change per launch, HDR on as played, precise tick off):

| Run | Change | Tells |
|---|---|---|
| A1 | 60 cap, current settings (Reflex, VSync on, `frames_queued=2`) | the problem: MsBetweenPresents vs MsBetweenDisplayChange, worst frames +-3 |
| A3 | 60, `present_limiter=precise` | H2 vs H3 |
| A9 | 60, `frames_queued=1` (Reflex) | GPU work in flight during the Reflex sleep (H2), the guest's lead (H3) |
| A5 | 237 | the high-cap reference |

## 13. Run A1 (2026-11-28 01:35-01:41, 60 cap, Reflex, VSync on, VRR, HDR, frames_queued=2)

Files:
- PresentMon `research-data/pm-p20-a1.csv` (6,705 presents, PM t 10-122 s; Hardware: Independent Flip, tearing
  allowed, SyncInterval 0);
- flip trace `user/logs/flip-traces/flip-trace-20261128-013517.csv` (with gpu_ready rows);
- WPR `research-data/wpr/session-20261128-014000.etl` (Jitter profile: no GPU queue events; saved 01:40:00.97).

Scripts: `scratchpad/p20/pm_stats.py`, `scratchpad/p20/flip_overlap.py`.

| PresentMon | sd | p99 | max | 1% low | 0.1% low | lag-1 |
|---|---|---|---|---|---|---|
| msBetweenPresents (our presents) | 0.019 ms | 16.71 | 17.12 | 59.69 | 58.92 | -0.36 |
| msBetweenDisplayChange (on screen) | 0.366 ms | 18.06 | 19.83 | 53.34 | 51.08 | -0.51 |

- msUntilRenderComplete (present call to the end of the present's GPU work): p50 0.37, p99 1.68, max 3.81 ms.
  msUntilDisplayed follows it (p50 0.47, p99 1.94, max 3.87).
- msUntilRenderStart: -16.30 ms (p50). The process's GPU work for a frame starts 0.37 ms after the previous
  present.
- Flip trace (after 240 s):
  - present_start intervals: sd 0.010 ms, max 17.06;
  - gpu_ready(N): 11.6-12.4 ms before present_start(N);
  - gpu_ready(N+1): 4.4-5.2 ms after present_start(N), in every one of 5,644 presents;
  - submit(N+1) (the game registers the flip): ~16 ms before present_start(N).

**Found:** the uneven pacing on screen is not in our presents (flat to 0.02 ms). It comes between the present and the
display: the present's GPU work (the driver's present-time copy, ~0.3 ms) sometimes finishes up to 3.8 ms late.

Mechanism (inferred from code plus these numbers, not yet seen on a GPU timeline):
- Frame N+1's whole GPU stream waits on its display buffer's label.
- `CompleteFlip(N)` resets the previous buffer's label right after present N (driver.cpp:1353-1359).
- So every frame's 4.5 ms of GPU work is released at the very instant the previous frame is presented, and races
  the driver's present work on the GPU. The GPU then idles for ~12 ms.
- At 237 FPS the GPU is busy all the time, so the present always queues behind about the same amount of work: small,
  steady variance (inferred).

This is H2/H3 territory but neither as written: the cause is the label release coupled to the present, with Reflex
or not.

Next:
- A GPU timeline (wpr-session.ps1 -Gpu, JitterGpu, DxgKrnl queue packets) to confirm the race.
- Candidate fix F1 (proposed, not built): reset the old buffer's label when the next flip is released (its contents
  were copied to the swapchain long before), not at flip completion. The frame's GPU work then runs right after the
  previous one instead of on top of the present.

## 14. F1 run (2026-11-28, `71ccb8d`, GOW3_EARLY_LABEL=1): worse, rejected

The user's five launches from 02:22 to 02:37, a first check of the behaviour by the overlays and on screen (no trace or
PresentMon, by design):
- 1% lows about 50 at 60;
- in the 80s at a 119 cap;
- as low as 150 at 237, with very visible judder when panning;
- flicker arguably worse.

Why (inferred): with Reflex, release(N) follows present(N-1) by ~0.35 ms. Moving the reset from the end of
`Flip(N-1)` to the start of `Flip(N-1)` frees each buffer one flip earlier, still at a present boundary. The
race stays, and the game runs one more frame ahead (card present/early-label).

Lesson: the GPU start of the next frame cannot be moved off the present by moving the label to another vblank-thread
event, because in Reflex mode every such event sits next to a present.

Next, before any other fix: see the GPU timeline (`wpr-session.ps1 -Gpu`, DxgKrnl queue packets) in a stock run.
It shows what the present's GPU work waits behind (our graphics queue, a copy queue, HAGS scheduling), and whether
the race model holds at all. `VK_KHR_present_wait` can't be the gate: on NVIDIA it returns at the present (T-V120b).

## 15. A1 re-read: what the late frames coincide with (2026-11-28, no new run)

The user's question: "with a 60 FPS cap in an area that can normally hit 200+ FPS, should the GPU work matter?" No.
The GPU and Windows power plans are both at maximum performance, so a power-state cause is unlikely too.

Method (scripts in the scratchpad's p20 folder):
- `pm_align.py` lines PresentMon up with the flip trace by the fine jitter of the present intervals: best offset
  corr 0.57 (next 0.29), mean difference 9.7 us. It then maps each frame to ETW time through the `wall` row.
- `late_neighbors.py` compares the CPU activity around late-displayed frames with the rest, using a 4 s export
  (`research-data/p20/a1-36-40.csv`: 18 late and 221 normal frames).
- `late_period.py` looks for periodicity.

Found:
- 170 of 6,704 frames were displayed more than 1.5 ms after their present. They come in **bursts** of 1-10 frames,
  a median 1.6 s apart (0.35-17 s).
- Inside a burst, the lateness **repeats every 3 frames (50 ms)**: the autocorrelation of msUntilDisplayed is +0.375
  at lag 3, the highest of all lags.
- Our present call is the same for late and normal frames (0.06-0.09 ms in vkQueuePresentKHR). No CPU competitor
  stands out.
- Around late frames, graphics-kernel activity is higher: dxgkrnl DPC 111 vs 71 us and ISR 135 vs 109 us per 5 ms
  window, dwm 60 vs 42 us.
- In the 39.0-39.2 s burst, NVIDIA Overlay.exe, NVDisplay.Container.exe, FvContainer.System.exe (NVIDIA FrameView)
  and PresentMon_x64.exe (the NVIDIA app's service, not our PresentMon) run in the window.

Hypothesis H6 (inferred, ranked first now): **other GPU / composition work at ~20 Hz in bursts delays the game's
flip.** The NVIDIA performance overlay (FrameView sampling, its OSD redraws) or DWM composing an overlay window is
the likeliest source. The overlay used to measure the problem may be part of it.

Test: a 60 cap with every overlay off (NVIDIA overlay and its performance panel, RTSS, Discord), measured by
PresentMon only and judged on screen. Compare with A1: on-screen sd 0.366 ms, 1% low 53.3, 0.1% low 51.1.

## 16. Overlays off (2026-11-28 02:51, stock build `ed284fb` settings, F1 off): H6 confirmed

Setup: NVIDIA Overlay and RTSS not running (Discord and NVIDIA's FvContainer still running in the background), 60
cap, Reflex, same spot. PresentMon `research-data/pm-p20-nooverlay.csv` (7,199 presents). Chart:
`research-data/p20/p20-overlay-ab.png` (`scratchpad/p20/pm_plot.py`).

| On screen (msBetweenDisplayChange) | sd | worst | 1% low | 0.1% low |
|---|---|---|---|---|
| A1, NVIDIA overlay on | 0.366 ms | 19.8 ms | 53.3 | 51.1 |
| overlays off, whole run | 0.166 ms | 24.2 ms | 58.2 | 51.4 |
| overlays off, after t = 20 s (the two spikes at 2 and 6 s follow clicking back into the game) | **0.038 ms** | **17.0 ms** | **59.5** | **59.0** |

Other numbers with the overlays off:
- msUntilDisplayed after 20 s: p99 0.43, max 0.72 ms (A1: p99 1.94, max 3.87).
- msInPresentAPI halved: mean 0.128 vs 0.283 ms (an overlay's hook in the present).
- Our presents are the same in both runs (sd 0.015 / 0.019 ms).

**Confirmed: the uneven on-screen pacing at a 60 cap came from the overlays, not from the port.** The bursts of late
flips with a 50 ms period (section 15) were overlay / composition work delaying the flip. The port's present path
(Reflex, presenting on the vblank thread) is flat to 0.02 ms. F1 (section 14) was aimed at a race that does not
explain it.

Open:
- Which overlay: the NVIDIA overlay (performance panel / FrameView), RTSS's OSD, or both. One at a time, PresentMon
  as the meter.
- Whether the 237-cap 1% lows (~180) and the panning judder there have the same source.
- Pick a measuring method that does not disturb the measurement: PresentMon, or the overlay with the fewest flip
  delays.

## 17. 237 cap, overlays off (2026-11-28 02:59)

Files: PresentMon `research-data/pm-p20-nooverlay-237.csv`; chart of all three runs
`research-data/p20/p20-runs.png`. At 60 with the overlays off, the user saw only one flicker.

The cap was not reached: the run averaged 214 FPS and the GPU was busy ~4.67 ms a frame (msGPUActive = the frame
interval), so it was **GPU-bound, not a headroom case**.

| after t = 20 s | average | 1% low | 0.1% low | sd | worst |
|---|---|---|---|---|---|
| on screen | 214.3 | 159.6 | 151.2 | 0.372 ms | 7.65 ms |
| presents | 214.3 | 175.5 | 164.9 | 0.229 ms | 7.20 ms |

- Each frame's GPU work starts ~0.38 ms before its present and ends ~4.3 ms after it (msUntilRenderStart -0.38,
  msUntilRenderComplete 4.28). The display follows the GPU's per-frame time, so the on-screen spread is the spread
  of GPU work per frame.
- That spread is two-peaked: on-screen 4.5 ms for 19,596 frames and 5.5-6.5 ms for 2,000.
- Not overlay-related, not the 60-cap mechanism: some frames cost the GPU ~1.5 ms more than others.

Open: which frames cost the GPU more, and why. Needs gpu_ready rows or the WPR GPU profile in a GPU-bound spot.

## 18. 237 heavy frames: more work, and only when the GPU is saturated (2026-11-28)

The 237 run split by frame (`scratchpad/p20/gpu_frames.py`):

| on screen | n | GPU busy | GPU start vs present |
|---|---|---|---|
| <= 4.8 ms | 21,032 | 4.57 ms | -0.35 ms |
| 5.3-6.0 ms | 1,489 | 5.64 ms | -0.76 ms |

- corr(on-screen interval, GPU busy) is +0.915. The slow frames are extra GPU work (~1.05 ms, one discrete chunk),
  not a late start.
- The heavy frames (8.5%) come ~18 times a second at irregular spacing (15-30 or 40-70 ms). They lock to no fixed
  period (16.7 / 33 / 42 / 50 ms: phase locking <= 0.06).

119 cap, overlays off, release build (03:18; PresentMon `research-data/pm-p20-nooverlay-119.csv`, the user's idea):
- on screen: average 119.0, 1% low 117.3, 0.1% low 116.5, sd 0.044 ms, worst 8.73 ms;
- GPU busy per frame: 4.5 ms 2.1%, 4.75 ms 82.3%, 5.0 ms 15.5%, max 5.17 ms, **no frame above 5.27 ms (237:
  2,011 of 23,575)**.

So **the extra ~1 ms chunk only exists when the GPU is saturated**: it is not occasional game work (that would show
at 119 too, absorbed by the headroom). Something about running the GPU back to back adds it.

Inferred candidates:
- queueing / overlap between consecutive frames;
- our stage B feeding the GPU just in time (GPU start 0.38 ms before the present at 237, 8.1 ms at 119);
- clock behaviour under full load.

Next: the GPU profiler at 237 (dev build, `GOW3_GPU_PROFILE=1`, `GOW3_GPU_PROFILE_SLOW=1.15`), which passes grow
in the heavy frames.

Chart of all four runs: `research-data/p20/p20-runs.png`.

## 19. GPU profiler run (dev, 03:29) and the WPR GPU timeline at 237 (03:37-03:41)

**GPU profiler (dev build, `GOW3_GPU_PROFILE=1`, `GOW3_GPU_PROFILE_SLOW=1.15`): inconclusive.**
- In the standing minute it found no slow scene parts.
- It profiled only ~72 scene frames a second of ~214: its 4-slice ring skips frames whenever the GPU is 3+ frames
  behind, which is exactly the saturated case.
- It also ends render passes for its timestamps.

**WPR `JitterGpu`:**
- Files: `research-data/wpr/p20-gpu237-20261128-034008.etl` (1.5 GB, 03:38:32-03:40:10), PresentMon
  `research-data/pm-p20-gpu237.csv`, flip trace `flip-trace-20261128-033706.csv`.
- Release build, 237 cap, overlays off, standing still.
- Exports: `research-data/p20/gpu237-60-62.csv` and `gpu237-80-82.csv` (2 s each).
- Scripts in `scratchpad/p20`: `gpu_packets.py` (DxgKrnl QueuePacket start/stop per context, HAGS), `order_test.py`,
  `slow_flips.py`.

The game's GPU contexts per frame (packet types: 0 render, 4 wait, 5 signal, 7 flip):
- C0 `...769890`: a wait, one large render packet of ~4.6 ms (the game frame), two tiny renders. Submitted
  ~0.2 ms after each present.
- C1-C3 `...a34750 / a35670 / a33c50`, in lockstep: a wait for C0's frame to finish, then two render packets
  (~0.3-0.5 and ~1.2 ms). Submitted 0.2-0.0 ms before the present call. They run alongside C0's next frame.
- C6 `...f4016190`: a wait for C1-C3, then the flip (type 7).
- `...77e00`: one 0.07 ms render per present, right after the present call.

| per flip (60-62 s; 80-82 s the same within 0.03 ms) | slow flips (> 5.3 ms, 35) | normal (<= 4.9 ms, 389) |
|---|---|---|
| game render on C0 | 4.67 | 4.63 |
| C0 idle before it | 0.04 | 0.04 |
| C1-C3 work after it | **2.43** | **1.92** |

- corr(flip interval, change in C1-C3 work from the previous flip) = **+0.965**.
- C1-C3 work spread: 1.5-2.5 ms (0.25 ms bins 1.5:53 1.75:103 2:136 2.25:94 2.5:39).
- The single-frame idea that the next frame's earlier submission causes it was checked over all 426 flips and is
  **refuted**: 34 of 35 slow flips had the C1-C3 work submitted first.

**Found:** at a saturated 237 cap the game's render is steady. The jitter is the GPU work between the game frame and
the flip (C1-C3), which runs alongside the next game frame and takes 1.5-2.5 ms depending on how it shares the GPU.
With headroom (119), the work after the present takes 0.32 ms (PresentMon msUntilRenderComplete).

Open: what C1-C3 is.
- The port creates one graphics VkQueue (`vk_instance.cpp` ~515, `queueCount` 1) plus the compute readback queue.
  So work running alongside C0 on three lockstep contexts is probably not all ours.
- Candidates: NVIDIA's DXGI present layer (`VK_LAYER_NV_present`, "Vulkan present method: layered on DXGI") copying
  into its DXGI buffers, or our presenter's blit / overlay.
- Discriminating checks: NVIDIA Control Panel "Vulkan/OpenGL present method" = Prefer native, and our built-in
  overlay off.

## 20. C1-C3 is NVIDIA's DXGI present layer; "Prefer native" did not apply (2026-11-28 04:12-04:15)

Run: release build, 237 cap, overlays off, NVIDIA Control Panel "Vulkan/OpenGL present method" = Prefer native (as
set by the user). It was the first run of `research/tools/capture-session.ps1` (F6 PresentMon, F8 WPR `-Gpu`; after
the `cdda6e6` fix).
- PresentMon: `research-data/pm/p20-native237-20261128-041408.csv`.
- WPR: `research-data/wpr/p20-native237-20261128-041423.etl`; export `research-data/p20/native237-100-102.csv`.

- PresentMon: unchanged against the DXGI run. On screen: average 214.8, 1% low 153.9, sd 0.419 ms (section 17:
  214.3 / 159.6 / 0.372). Runtime still **DXGI**, Hardware: Independent Flip.
- GPU contexts: the same structure, C1-C3 included.
- **Submitting threads** (QueuePacket/Start ThreadID, sampled stacks via `etw_thread_profile.py`):
  - 24944 = stage B (`DrawPipe::Run`): the game frame on C0.
  - 25144 = our vblank thread (`VideoOutDriver::PresentThread` -> `Presenter::Present`, Reflex): our blit on C0 (the
    same queue as the game, tiny packets).
  - **22280 = no runtime code at all, only system / driver samples. It makes the DXGI Present call and submits all
    of C1-C3 and the flip.**

**Found: C1-C3 (the 1.5-2.5 ms of GPU work per frame whose variation makes the 237 jitter, section 19) is NVIDIA's
Vulkan-on-DXGI present layer (`VK_LAYER_NV_present`) on its own thread and contexts, not port code.** Alone (119
cap) the work after the present takes ~0.3 ms. At a saturated GPU it shares the GPU with the next game frame and
stretches to 1.5-2.5 ms, unevenly.

"Prefer native" did not take effect in this launch (DXGI runtime, the layer's thread present).

Options:
1. Native present done right: the setting on the profile of the exe that runs (`out\medievil-runtime.exe`, or
   global), the game started after the change. Watch for DWM composition / VRR in native mode
   (`display_mode=fullscreen`).
2. GPU headroom: a cap just below the GPU-bound rate (~200 here) should give the layer idle time, as at 119 (flat).
3. Port-side (later): gate the next frame's GPU start behind the layer's work (a present fence from
   VK_EXT_swapchain_maintenance1, if NVIDIA's layer signals it after its copy).

## 21. 200 cap (new launcher / menu value, `437cbac`): the present layer runs alone again (2026-11-28 04:46)

Run: release build `437cbac`, 200 cap (Reflex interval 5000 us), overlays off, same spot.
- PresentMon `research-data/pm/p20-cap200-20261128-044641.csv` (F6, 60 s).
- WPR `research-data/wpr/p20-cap200-20261128-044706.etl` (saved before the hitch below, so the hitch is not in it).
- The global "Prefer native" from section 20 may still have been set; it has no effect either way (DXGI in every
  run).

| on screen | avg | 1% low | 0.1% low | sd | p99 | worst |
|---|---|---|---|---|---|---|
| 200 cap, without 49-54 s | 200.0 | **181.1** | 146.4 | **0.105 ms** | **5.22** | 7.90 |
| 237 cap (section 17) | 214.3 | 159.6 | 151.2 | 0.372 ms | 6.16 | 7.65 |

- The present's GPU work finishes 0.32 ms after the present call (p99 0.41) at 200, against 4.32 (p99 5.07) at 237.
  With ~0.33 ms of GPU idle per frame (4.67 ms of GPU work in 5.00 ms), NVIDIA's layer no longer shares the GPU
  with the next frame. **Confirmed: the 237 jitter is GPU saturation stretching the layer's work.**
- 49-54 s: a 23.4 ms present (and 28.8 ms on screen) with disturbed frames around it. That is a hitch in our
  presents, not the layer. It sets the whole run's 0.1% low (93.6). **Cause (the user, matched by time): WPR
  restarting its ring** after the F8 save. The save ran 04:47:06-04:47:31, the ETL was finished at 04:47:31, and the
  hitch is at 04:47:31.9. The 25 s of saving itself showed no stall. `capture-session.ps1` now restarts the ring only
  after a running PresentMon recording ends.

Practical rule (inferred): cap a little below what the GPU sustains in the heaviest views you care about. The cost
is the average (214 -> 200 here); the gain is steadier frames (on-screen 1% low +21 FPS, spread / 3.5).

## 22. SDR presents natively, HDR always goes through NVIDIA's DXGI layer (2026-11-28 05:08-05:11)

Run: release `5e27541`, **237 cap (intended), HDR off** (`hdr_output=0`), NVIDIA "Prefer native" set (the user:
set for every run since section 20).
- PresentMon `research-data/pm/p20-cap200-sdr-20261128-051009.csv` (the tag says cap200; the cap was 237).
- WPR `research-data/wpr/p20-cap200-sdr-20261128-051041.etl`; export `research-data/p20/sdr237-150-152.csv`
  (game PID 20684).

PresentMon: Runtime **Other** (not DXGI), **Hardware: Legacy Flip**.

| on screen at 237 | avg | 1% low | 0.1% low | sd |
|---|---|---|---|---|
| HDR, DXGI layer (section 17) | 214.3 | 159.6 | 151.2 | 0.372 ms |
| **SDR, native** | **237.0** | **195.9** | **172.7** | **0.206 ms** |

- Presents sd 0.024 ms. msUntilRenderComplete 0.01 ms (HDR 237: 4.3).
- GPU per frame 4.20 ms (HDR: 4.67), so the cap holds.
- msUntilDisplayed 0.37-3.1 ms, lag-1 -0.44: some display-side jitter remains.

GPU contexts (SDR, native):
- the main context, submitted by 14932 (stage B) and 18324;
- one present context `...54757c90` with 2 render packets per frame (~0.67 ms submit -> done), submitted by 18324
  only;
- an MMIO flip (type 3) context, also from 18324.
- Game present events: Flip + MMIOFlipMultiPlaneOverlay.
- **No three lockstep contexts and no separate driver thread**: the present work is submitted on the presenting
  thread itself.

Sources (forum posts, not NVIDIA documentation):
- NVIDIA developer forum 312536 (user, 2024-11-07): Nsight shows the layered path doing "some copy" on a DX12
  context before presenting; "Prefer native" cut present time from ~0.4 to ~0.02 ms.
- 372433 (2026-06): NVIDIA staff on the two paths: "it reflects the capabilities of the underlying OS APIs".
- No source says when the driver picks the layered path, or that HDR forces it.

**Found (by observation, not documented):** with "Prefer native" set, every HDR10 run (A2B10G10R10 /
Hdr10St2084EXT swapchain) went through the DXGI layer and the SDR run did not.
- Likely reason (inferred): the native path flips through the kernel (MMIO flip) and has no way to signal the HDR
  colour space to Windows, which DXGI does (SetColorSpace1).

Next test: whether an scRGB swapchain (R16G16B16A16Sfloat / ExtendedSrgbLinearEXT, also offered) stays native.
- A diagnostic switch picking that format (colours wrong for the test, PresentMon's Runtime column is the answer).
- If it stays native, a real scRGB output (PQ -> linear, white at 80 nits) in the HDR pass.

## 23. R1 / R2 / R2b: no way to keep HDR native on this driver (2026-11-29)

Build `f9d8b62` (card present/hdr-present-path-tests), Prefer native set, 237 cap, PresentMon via
capture-session.ps1 (`research-data/pm/`).

| run | swapchain | where | present path (PresentMon) | on screen 1% low / 0.1% low / sd |
|---|---|---|---|---|
| R1 `p20-r1-exclusive-20261129-145144` | HDR10 + exclusive fullscreen `app` (acquire: Success) | level | **DXGI**, Independent Flip 0-46 s, Composed: Flip after an alt-tab | - |
| R2 `p20-r2-scrgb-20261129-152425` | scRGB R16G16B16A16 / extended sRGB linear | **main menu** (menu invisible in scRGB) | **DXGI**, Independent Flip | 200.4 / 167.7 / 0.100 ms |
| R2b `p20-r2-scrgb-20261129-152941` (tag reused; the log shows HDR10, no switch) | HDR10 | same main menu | DXGI, Independent Flip | 202.5 / 175.0 / 0.204 ms |

**Confirmed: with "Prefer native", every HDR swapchain (HDR10, HDR10 with exclusive fullscreen, scRGB) goes
through NVIDIA's DXGI layer; only SDR presents natively.**
- R1's swapchain recreated 12 times (3840x2160 / 0x0) after the alt-tab: exclusive loss -> recreation. Keep
  `GOW3_FULLSCREEN_EXCLUSIVE` off.
- The main menu does not show the in-level problem in either format (no 5.5 ms+ cluster), so whether scRGB makes the
  layer's work steadier in a level is open (R2 inconclusive on that).

Next: DXGI's cost.
- The layer's copy runs on its own GPU contexts: ~0.3 ms alone, 1.5-2.5 ms and uneven when the next game frame
  saturates the GPU (sections 19-21).
- Candidate lever: GPU scheduling priority. The driver offers VK_KHR_global_priority / VK_EXT_global_priority
  (+ query). Our graphics queue at LOW should let Windows' hardware scheduler run the layer's copy (normal priority)
  first.
- Other levers: a cap below the GPU-bound rate (works, section 21); an scRGB output in a level, if it proves steadier.

## 24. SDR through the DXGI layer (NVIDIA "Prefer layered on DXGI swapchain", the user's idea; 2026-11-29)

Runs: 237 cap, HDR off, same in-level spot, build `f9d8b62`.
- 15:43: PresentMon only (`research-data/pm/p20-r2-scrgb-20261129-154310.csv`, old tag).
- 15:50: PresentMon + WPR JitterGpu (`p20-sdr-dxgi-20261129-155021.csv`, `wpr/p20-sdr-dxgi-20261129-155109.etl`;
  exports `research-data/p20/sdrdxgi-160-162.csv` and `sdrdxgi-153-155.csv`).
- Both runs: DXGI, Hardware: Independent Flip.

| on screen at 237 | avg | 1% low | 0.1% low | sd | GPU busy / frame |
|---|---|---|---|---|---|
| SDR native (05:10, section 22) | 237.0 | 195.9 | 172.7 | 0.206 | 4.20 |
| SDR DXGI, PresentMon only (15:43) | 219.5 | 204.7 | 160.1 | 0.090 | 4.56 |
| SDR DXGI, with WPR GPU tracing (15:50) | 219.2 | 171.6 | 161.1 | 0.238 | 4.56 |
| HDR10 DXGI (02:59, section 17) | 214.3 | 159.6 | 151.2 | 0.372 | 4.67 |

Share of frames over 5.3 ms on screen, per 5 s window:

| run | per 5 s window |
|---|---|
| HDR10 DXGI | 20 18 20 17 9 9 7 8 7 8 8 8 9 8 8 4 3 4 3 5 5 2 |
| SDR DXGI (15:43) | 0 0 0 0 0 0 1 1 0 0 0 0 |
| SDR DXGI with WPR (15:50) | 10 2 5 0 0 4 0 3 0 3 1 6 |
| SDR native with WPR | 1 0 0 ... |

GPU timeline (`slow_flips.py`, now taking the context ids):
- In SDR the layer runs the same three lockstep contexts from its own thread (29864) as in HDR10.
- Its work per flip averages ~1.9 ms in both modes and both windows. Only the spread differs:

| window | layer work per flip (sd) | flip interval sd | slow flips |
|---|---|---|---|
| calm (153.3-155.3 s) | 1.92 ms (**0.033**) | 0.058 ms | 0 of 437 |
| bad (160-162 s) | 1.90 ms (**0.415**), 1.5 or 2.5 ms | 0.475 ms | 43 of 437 |
| HDR10 (80-82 s, section 19) | 1.97 ms (0.281) | 0.293 ms | 34 of 425 |

**Found:**
1. The DXGI layer costs throughput in SDR too: ~0.36 ms of GPU a frame (237 held natively, 219.5 through DXGI).
2. Its uneven mode (the layer's work alternating ~1.5 / ~2.5 ms against a steady game render) is **not
   HDR-specific**. SDR through DXGI enters it in bursts (here with WPR's GPU tracing running; almost never without).
   HDR10 is in it most of the time.
3. Why the layer's work flips between the steady and the alternating mode is not known. The game's render and
   submission timing are the same in both (C0 4.52 ms, submitted ~1.95 ms ahead, 0.04 ms idle).

Next: the GPU priority test (our queue at LOW so Windows' scheduler runs the layer's copy first): should keep the
layer's work short and steady in either mode.

## 25. Our graphics queue at LOW global priority: the DXGI layer's work runs first (2026-11-29, confirmed)

Build `ebf4c30`, `GOW3_QUEUE_PRIORITY=low` (start-up: "Vulkan: graphics queue global priority Low"), HDR10, 237
cap, same in-level spot, DXGI / Hardware: Independent Flip.

Runs:
- Q1 PresentMon only: `research-data/pm/p20-q1-low-20261129-163905.csv`.
- Q1 with WPR JitterGpu: `pm/p20-q1-low-gpu-20261129-172629.csv` + `wpr/p20-q1-low-gpu-20261129-172719.etl`
  (export `research-data/p20/q1low-110-112.csv`, PID 31296). An earlier save,
  `wpr/p20-q1-low-gpu-20261129-172403.etl`, is not used.

| HDR10, 237 cap, on screen | avg | 1% low | 0.1% low | sd | worst | % > 5.3 ms per 5 s |
|---|---|---|---|---|---|---|
| default priority (02:59, section 17) | 214.3 | 159.6 | 151.2 | 0.372 | 7.65 | 20 18 20 17 9 9 7 8 ... 2 |
| **LOW (Q1, 16:39)** | **226.5** | **209.0** | **188.8** | **0.098** | **5.84** | **1 0 0 0 0 0 0 0 0 0 0 0** |

- msUntilRenderComplete is 2.67 ms (default: 4.28). GPU busy per frame is 4.41 ms (4.67).
- The user: frame rate much more consistent, average higher, HDR now not far from SDR.

GPU timeline (`slow_flips.py`, 2 s each):

| per flip | default (80-82 s, 03:38) | LOW (110-112 s, 17:27) |
|---|---|---|
| layer work (NVIDIA's contexts, wait end -> flip) | 1.97 ms, sd 0.281, 1.5-2.5 | **0.26 ms, sd 0.075** |
| game render on C0 | 4.63 | 4.48 |
| flip interval sd | 0.293 | **0.126** |
| slow flips (> 5.3 ms) | 34 of 425 | **0 of 439** |

**Confirmed:**
- With our queue at LOW, Windows' scheduler runs the layer's copy as soon as our frame is done: ~0.26 ms, as when
  the GPU was idle (119 cap: 0.32).
- The game's render does not get slower.
- The two-peaked on-screen pattern of HDR10 (and of SDR through DXGI) came from the copy sharing the GPU with our
  next frame at equal priority.

Open:
- A same-day baseline (Q0: the same without the switch) to rule out anything else.
- Risk: other processes' GPU work can now get ahead of the game. Check with a browser / video playing, and on SDR
  native and AMD / Deck (on by default only where it helps: NVIDIA + a DXGI-layered present).
- A launcher setting or default is to be proposed after Q0.
- Research on DXGI-layered pacing (present modes, image count, other costs):
  `scratchpad/p20/research-dxgi-layer.md` (pending).

### 25a. Q0, the same-day baseline (18:31, `p20-q0-default-20261129-183112`)

Same exe as Q1 (16:03 build), default priority (no priority line in the log), HDR10, 237 cap, same spot.

| HDR10, 237 | avg | 1% low | 0.1% low | sd | % > 5.3 ms per 5 s | msUntilRenderComplete |
|---|---|---|---|---|---|---|
| Q0 default | 215.9 | 165.5 | 152.6 | 0.255 | 7 3 4 4 4 3 6 5 6 5 6 3 | 4.28 |
| Q1 LOW | 226.5 | 209.0 | 188.8 | 0.098 | 1 0 0 0 0 0 0 0 0 0 0 0 | 2.67 |

**Confirmed on the same day:** LOW priority is worth +10.6 FPS average, +43.5 on the 1% low, +36 on the 0.1% low,
and the 5.3 ms+ frames (3-7% of every 5 s) go away.

## 26. Reflex R1 markers on top of LOW priority (M1, 2026-11-29): slightly worse, off again

Build `91c2fd3` (merge of `reflex-markers`), HDR10, 237 cap, same spot, `GOW3_QUEUE_PRIORITY=low` +
`GOW3_REFLEX_MARKERS=1` ("Vulkan: Reflex frame markers R1 ... on"). PresentMon `pm/p20-m1-markers-20261129-184155`
(with the frame trace) and `-185022` (without).

| HDR10 237, LOW | avg | 1% low | 0.1% low | sd | presents sd | in present call |
|---|---|---|---|---|---|---|
| Q1, no markers | 226.5 | 209.0 | 188.8 | 0.098 | 0.063 | 0.122 |
| M1 + frame trace | 223.9 | 202.0 | 172.9 | 0.118 | 0.095 | 0.153 |
| M1, no trace | 223.7 | 205.0 | 173.6 | 0.116 | 0.105 | 0.150 |

- The user saw small 0.1% spikes while panning, as with R1 modes 1 and 2 in November.
- The trace is not the cause (both M1 runs agree). The markers make our presents less even, and the present call
  is ~0.03 ms longer (more marker calls).
- M2 not run. `GOW3_REFLEX_MARKERS` stays off (default).

Left untried: **R2**, the simulation markers from the game thread's own frame (and possibly Reflex's sleep there).
- No hook for the game thread's frame exists yet.
- Candidate anchor: the game thread's once-per-frame guest wait. GOW3_WAIT_SITES (dev) lists waits by guest call
  site with calls/s; at a 119 cap a per-frame wait shows ~119/s. It does not record the thread yet.

## 27. R2 step 1: where the game thread's frame starts (wait trace, 2026-11-29 19:09)

Run: dev build (`medievil-runtime-dev.exe` 2026-11-28 03:13), 119 cap, in-level, ~30 s still then ~30 s panning,
frame trace `flip-trace-20261129-190902.csv`, `GOW3_WAIT_TRACE` (waits >= 0.5 ms) to
`research-data/p20/wait-trace-r2-20261129.csv`. Scripts: `scratchpad/p20/wait_rates.py`, `main_episodes.py`,
`episodes_vs_flips.py`.

- The main thread (UE4's game thread) has **no single once-per-frame wait**. Its long waits are all
  `cond_timedwait` at `guest+0x70df3a`: 635 a second, mean 1.05 ms, 67% of its time.
  - This is the guest's generic condition-wait wrapper; the pool threads use the same site.
  - It fits UE4 waiting for the render thread in 1 ms slices (`GTimeToBlockOnRenderFence` = 1 ms) [inference].
- Grouped into back-to-back runs (gap <= 0.3 ms): 177 runs a second, about 1.5 per frame. Run ends per frame
  (flipdone to flipdone): one run 4,026 frames, two 2,631, three 421.
- **One class of runs ends at a fixed phase:** 1.0-2.0 ms after the guest's flip registration (`submit`), 6,189 of
  10,598 ends. That is the first run end after each flip: median 1.65 ms after flipdone (p10 0.82, p90 2.20).
  The other runs end anywhere 4-8.5 ms into the frame (mid-frame task waits).
- **Found, the anchor for R2:** the game thread's frame starts when its wait loop at `guest+0x70df3a` ends for the
  first time after a flip submit (the render thread has taken the previous frame). [Inference from timing; the
  guest code at that site is not yet read.]

R2 design (proposal, not built):
- R2a, markers: in the `cond_timedwait` HLE, on the main thread, at a successful (signalled, not timed-out)
  return from this site, and only for the first such return after a flip submit:
  - SIMULATION_START for the next frame ID;
  - SIMULATION_END at the game thread's next hand-off. Candidates: the next entry into the wait loop, or the
    render thread's frame begin.
  - RENDERSUBMIT_* from stage A as in R1.
- R2b, the sleep: Reflex's `vkLatencySleepNV` called at that point, before the HLE returns to the game thread,
  instead of before the present. The game thread then starts each frame when Reflex wants it to, as Reflex is
  designed.

## 28. R2a (game-thread simulation start, `eb6c1fb`) against a like-for-like baseline: worse (2026-11-29)

Both runs: build `eb6c1fb`, HDR10, 237 cap, LOW priority, same spot; the first ~18 s still, then panning.
- M3: `GOW3_REFLEX_MARKERS=3`, `pm/p20-m3-r2a-20261129-192923`; log "4927 of 5000 frames had the game thread's
  start, 73 not, 0 dropped".
- Q1-pan: markers off, `pm/p20-q1-pan-20261129-195733`.

| on screen | avg | 1% low | 0.1% low | sd | present call |
|---|---|---|---|---|---|
| Q1-pan, still (0-18 s) | 227.3 | 205.6 | 172.4 | 0.110 | 0.139 |
| M3 R2a, still | 220.3 | 199.5 | 160.8 | 0.126 | 0.150 |
| Q1-pan, panning (20-60 s) | **227.1** | **210.1** | **202.6** | **0.110** | 0.143 |
| M3 R2a, panning | 223.2 | 203.0 | 179.9 | 0.153 | 0.152 |

**Confirmed: every marker mode tried makes pacing worse than plain Reflex** (R1 modes 1 and 2 in November; M1
section 26; R2a here). R2a: -4 FPS average, -7 on the 1% low and -23 on the 0.1% low while panning, sd +40%.
- R2a's pairing works (98.5%), so this is not wrong IDs. The likely reason [inference]: with markers, Reflex's
  low-latency mode actively shortens the CPU-to-GPU queue (sleeps longer and more variably), costing throughput
  and evenness on this GPU-bound, deeply pipelined path. Plain Reflex, which sees ~0 CPU time per frame, sleeps
  only to the cap.
- R2b (the sleep at the game thread's frame start) remains possible with the same hook, but on this evidence
  markers work against us. `GOW3_REFLEX_MARKERS` stays off.

## 29. R2b (the Reflex sleep on the game thread, `849a292`): unusable; Reflex markers retired (2026-11-29)

Run 20:20, `GOW3_REFLEX_MARKERS=4`, LOW priority, HDR10, 237 cap; no PresentMon capture.
- The user: **the cap was no longer enforced**. The frame rate bounced off the VSync limit, and even in a heavier
  view below the cap there was a lot of jitter and visible judder.
- Log: no fault, normal exit. Pairing broke down: "of 5000 frames at stage A, 2329 had the game thread's start,
  2671 not" (R2a: 4927).
- Inference: with the sleep on the game thread, the first-wake-after-a-flip-submit gate misses about half the frames.
  Reflex's sleep / simulation / present model no longer lines up, and its minimum interval is not applied to the
  presents (which no longer wait).

**Verdict: every Reflex marker variant (R1 modes 1 / 2, M1, R2a, R2b) is worse than plain Reflex here.**
- `GOW3_REFLEX_MARKERS` stays off. The code stays behind the switch (card present/reflex-markers-r1).
- Best configuration measured: plain Reflex (sleep before the present) + the graphics queue at LOW global priority.
  At HDR10 237 while panning: 227.1 average, 1% low 210.1, 0.1% low 202.6, sd 0.110 ms (section 28).

Next: LOW priority as a real setting (section 25 open items).
