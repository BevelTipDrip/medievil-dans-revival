Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 03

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
