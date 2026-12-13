Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 09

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
