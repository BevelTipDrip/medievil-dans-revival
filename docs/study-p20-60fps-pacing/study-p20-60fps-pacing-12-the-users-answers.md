Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 12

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
