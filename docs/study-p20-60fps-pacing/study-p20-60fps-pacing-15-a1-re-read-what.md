Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 15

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
