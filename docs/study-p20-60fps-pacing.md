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

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [1. Summary](study-p20-60fps-pacing/study-p20-60fps-pacing-01-summary.md) · 2026-11-28
- 02 · [2. The configuration actually in force](study-p20-60fps-pacing/study-p20-60fps-pacing-02-the-configuration-actually-in-force.md) · 2026-11-28
- 03 · [3. Q1: from "the game finished a frame" to `vkQueuePresentKHR` at a 60 cap](study-p20-60fps-pacing/study-p20-60fps-pacing-03-q1-from-the-game-finished.md) · 2026-11-28
- 04 · [4. Q2: where a frame could come out one tick early or late; "tick = cap" at 60](study-p20-60fps-pacing/study-p20-60fps-pacing-04-q2-where-a-frame-could.md) · 2026-11-28
- 05 · [5. Q3: timers, waits, their overshoot, and the spins](study-p20-60fps-pacing/study-p20-60fps-pacing-05-q3-timers-waits-their-overshoot.md) · 2026-11-28
- 06 · [6. Q4: what Reflex does at 60 here; would the reflex-markers branch change it?](study-p20-60fps-pacing/study-p20-60fps-pacing-06-q4-what-reflex-does.md) · 2026-11-28
- 07 · [7. Q5: skipped (user's decision)](study-p20-60fps-pacing/study-p20-60fps-pacing-07-q5-skipped.md) · 2026-11-28
- 08 · [8. Q6: capture plan (WPR + flip trace, aligned; the user's next session after the drive copy)](study-p20-60fps-pacing/study-p20-60fps-pacing-08-q6-capture-plan.md) · 2026-11-28
- 09 · [9. Q7: ranked hypotheses](study-p20-60fps-pacing/study-p20-60fps-pacing-09-q7-ranked-hypotheses.md) · 2026-11-28
- 10 · [10. Other findings on the way (found, not acted on)](study-p20-60fps-pacing/study-p20-60fps-pacing-10-other-findings-on-the-way.md) · 2026-11-28
- 11 · [11. Questions for the user before the session](study-p20-60fps-pacing/study-p20-60fps-pacing-11-questions-for-the-user-before.md) · 2026-11-28
- 12 · [12. The user's answers (2026-11-28) and the new ranking](study-p20-60fps-pacing/study-p20-60fps-pacing-12-the-users-answers.md) · 2026-11-28
- 13 · [13. Run A1 (2026-11-28 01:35-01:41, 60 cap, Reflex, VSync on, VRR, HDR, frames_queued=2)](study-p20-60fps-pacing/study-p20-60fps-pacing-13-run-a1.md) · 2026-11-28
- 14 · [14. F1 run (2026-11-28, `71ccb8d`, GOW3_EARLY_LABEL=1): worse, rejected](study-p20-60fps-pacing/study-p20-60fps-pacing-14-f1-run.md) · 2026-11-28
- 15 · [15. A1 re-read: what the late frames coincide with (2026-11-28, no new run)](study-p20-60fps-pacing/study-p20-60fps-pacing-15-a1-re-read-what.md) · 2026-11-28
- 16 · [16. Overlays off (2026-11-28 02:51, stock build `ed284fb` settings, F1 off): H6 confirmed](study-p20-60fps-pacing/study-p20-60fps-pacing-16-overlays-off.md) · 2026-11-28
- 17 · [17. 237 cap, overlays off (2026-11-28 02:59)](study-p20-60fps-pacing/study-p20-60fps-pacing-17-237-cap-overlays-off.md) · 2026-11-28
- 18 · [18. 237 heavy frames: more work, and only when the GPU is saturated (2026-11-28)](study-p20-60fps-pacing/study-p20-60fps-pacing-18-237-heavy-frames-more-work.md) · 2026-11-28
- 19 · [19. GPU profiler run (dev, 03:29) and the WPR GPU timeline at 237 (03:37-03:41)](study-p20-60fps-pacing/study-p20-60fps-pacing-19-gpu-profiler-run.md) · 2026-11-28
- 20 · [20. C1-C3 is NVIDIA's DXGI present layer; "Prefer native" did not apply (2026-11-28 04:12-04:15)](study-p20-60fps-pacing/study-p20-60fps-pacing-20-c1-c3-is-nvidias-dxgi.md) · 2026-11-28
- 21 · [21. 200 cap (new launcher / menu value, `437cbac`): the present layer runs alone again (2026-11-28 04:46)](study-p20-60fps-pacing/study-p20-60fps-pacing-21-200-cap.md) · 2026-11-28
- 22 · [22. SDR presents natively, HDR always goes through NVIDIA's DXGI layer (2026-11-28 05:08-05:11)](study-p20-60fps-pacing/study-p20-60fps-pacing-22-sdr-presents-natively-hdr-always.md) · 2026-11-29
- 23 · [23. R1 / R2 / R2b: no way to keep HDR native on this driver (2026-11-29)](study-p20-60fps-pacing/study-p20-60fps-pacing-23-r1-r2-r2b-no-way.md) · 2026-11-29
- 24 · [24. SDR through the DXGI layer (NVIDIA "Prefer layered on DXGI swapchain", the user's idea; 2026-11-29)](study-p20-60fps-pacing/study-p20-60fps-pacing-24-sdr-through-the-dxgi-layer.md) · 2026-11-29
- 25 · [25. Our graphics queue at LOW global priority: the DXGI layer's work runs first (2026-11-29, confirmed)](study-p20-60fps-pacing/study-p20-60fps-pacing-25-our-graphics-queue-at-low.md) · 2026-11-29
- 26 · [26. Reflex R1 markers on top of LOW priority (M1, 2026-11-29): slightly worse, off again](study-p20-60fps-pacing/study-p20-60fps-pacing-26-reflex-r1-markers-on-top.md) · 2026-11-29
- 27 · [27. R2 step 1: where the game thread's frame starts (wait trace, 2026-11-29 19:09)](study-p20-60fps-pacing/study-p20-60fps-pacing-27-r2-step-1-where.md) · 2026-11-29
- 28 · [28. R2a (game-thread simulation start, `eb6c1fb`) against a like-for-like baseline: worse (2026-11-29)](study-p20-60fps-pacing/study-p20-60fps-pacing-28-r2a.md) · 2026-11-29
- 29 · [29. R2b (the Reflex sleep on the game thread, `849a292`): unusable; Reflex markers retired (2026-11-29)](study-p20-60fps-pacing/study-p20-60fps-pacing-29-r2b.md) · 2026-11-29
