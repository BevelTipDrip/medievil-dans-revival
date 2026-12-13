Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 06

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
