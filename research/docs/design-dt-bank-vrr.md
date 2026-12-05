# DeltaTime bank under VRR: a smoothed time step (branch dt-bank-vrr, 2026-12-03)

Goal: even camera motion at the user's settings (237 FPS cap, G-Sync, Reflex, VSync off = Mailbox), as the DeltaTime
bank (card ue4/dt-bank, `GOW3_DT_BANK=1`) gives on a fixed display. Status: design; the measuring tools are ready, no
runtime code. Tags: [run] measured, [model] research/tools/models/dt_bank_vrr_sim.py, [inferred].

## 1. The problem

- The game moves the camera by `FApp::DeltaTime`, the time between two game-thread frame starts. Frame starts wobble
  around their paced slot: at 60 Hz the game's submit gap was 16.3-17.0 ms (p1-p99) while every present was one refresh
  apart [run 2026-12-02 23:50]; without the bank a slow pan's step changed up to 3.5-4.2 px from frame to frame (6 %).
- At 237 FPS the frame is 4.22 ms, so the same absolute wobble is a larger share: +-0.5 ms of start jitter gives a raw
  DeltaTime change of 44 % p99 from frame to frame [model]. Not measured yet at 237 [the "before" run, section 5].
- The bank as built (whole paced periods) is right on a fixed display, where frames are shown for whole refreshes. Under
  VRR each frame is shown when it is presented, so the time between images is the present gap, not a whole number of
  periods. A game running just under the cap (0.3 % over P on average) gets a doubled step 18 times in 6,000 frames
  [model]; G-Sync shows each as a hitch (a 2P step on a normal-length frame). So the bank stays off under VRR.

## 2. What the time step should be under VRR

- Frame N is on screen from its present until the next; the motion the eye sees between images N-1 and N happens over
  `shown(N) - shown(N-1)`. The ideal DeltaTime for frame N is that gap, but the game thread starts frame N one to three
  frames before it is shown, so it is not known yet.
- When the limiter or Reflex holds the cap, presents are released on the cap's slots and the gaps are even; the frame
  starts follow them with their own wobble [run: at 60, presents within 16.47-16.87 ms p1-p99, frame starts
  16.28-17.06]. Then the right step is a steady one at the presents' rate.
- When the game falls below the cap (heavy views), the presents follow the game; the step should follow the new rate
  quickly, but without carrying each frame's wobble.

## 3. Options

| Option | Under VRR | Verdict |
|---|---|---|
| Raw DeltaTime (now, bank off) | every frame-start wobble on screen | the baseline |
| Whole-period bank (`=1`) | doubled steps just under the cap | fixed refresh only |
| Epic's DeltaTimeSmoother (an average of ~10 frames, the difference absorbed) | steady, lags rate changes | close to the chosen design, no rate tracking |
| Present-gap time step (Unity 2020.2: DeltaTime from the display's own timing) | right in principle; the known gaps are 2-3 frames old, and our present returns are noisy (section 5) | a later refinement: feed the loop's rate from present gaps |
| **Smoothed bank (chosen)**: a second-order loop on the bank | steady at the cap, tracks rate changes, game time stays with real time | build behind `GOW3_DT_BANK=2` |

## 4. The smoothed bank

State: S, the rate (seconds a frame); E, a fast average of DeltaTime (~8 frames); bank, measured minus given time.
Each game frame, after the game's own `UpdateTimeAndHandleMaxTickRate` (the same hook as `=1`):

1. `dt` outside S/4 .. 4S (load, pause, hitch): raw, the bank emptied (as `=1`).
2. `E += (dt - E) / 8`; if `|E - S| > 10 % of S`: `S = E` (a real rate change: follow it at once).
3. `x = bank + dt - S` (time owed beyond one frame at the rate); out = `S + x / 16`, kept within S/2 .. 2S;
   `bank += dt - out`; `S += x / 128`. (As first written, `bank += dt; out = S + bank / 16; bank -= out; S += bank / 256`:
   the output was right but S settled 1/16 below the true frame time, 6 % from the re-lock threshold, so plain jitter
   could re-lock it; found by the unit test, built as corrected. The table below is the first form; the corrected
   form gives the same jitter figures, 6.1 ms behind at the 237 -> 180 step, within 1 ms after 64 frames.)
4. `FApp::DeltaTime = out`. S starts at the paced period P when there is one (the limiter's, Reflex's), else the first dt.

The bank term keeps game time with real time (no drift, no slow motion); the slow S term removes any steady offset (a
game running a fraction under the cap gets that exact rate, no doubled steps); the re-lock handles a sudden change.

Model results (frame starts +-0.5 ms around their slots, 6,000 frames; [model], reproduce with the script):

| Case | Raw change p99 | Smoothed change p99 / max | Game time vs real, max |
|---|---|---|---|
| on the cap | 44.6 % | 1.35 % / 1.46 % | 0.66 ms |
| 0.3 % under the cap | 43.4 % | 1.32 % / 1.46 % (whole periods: 18 doubled steps) | 0.66 ms |
| 237 to 180 FPS at once | 38.9 % | 1.25 % / 12.2 % (one step at the re-lock) | 3.7 ms, back within ~40 frames |
| ramp 237 to 160 FPS | 34.6 % | 1.13 % / 1.43 % | 0.70 ms |
| 2:1 alternation 0.8 / 1.2 P | 50.0 % | 1.26 % / 1.26 % | 0.42 ms |

With +-0.25 ms jitter the smoothed change halves (0.67 %). Gains tried: 1/8 and 1/128 (2.8 %, the 180 FPS step
6 ms behind), 1/32 and 1/1024 (0.7 %, 23 ms behind without the re-lock); a gain boost while the bank held more than a
frame made the gains chatter under plain jitter (6-30 %) and was dropped.

Limits [inferred]: when frames really vary one by one (GPU-bound with uneven frames), the smoothed step does not follow
each frame's own gap, so the screen speed varies by those frames' unevenness (the raw step was not aligned to them
either: it measures frame starts, not presents). After a sudden rate change the step is off the new rate by up to
14 % for ~20 frames (0.1 s).

Switches: `GOW3_DT_BANK=2` the smoothed bank always (for the A/B); `=1` unchanged. Later, if it holds: `=1` choosing by
itself (whole periods while display lock locks; smoothed under VRR or without a lock). The log names the mode; a
summary of re-locks and outliers at exit (through the runtime's exit hook: the `=1` atexit summary never printed).

## 5. Measuring

The pixel step alone is not the measure under VRR: the screen speed is the step over the time the frame was shown.
`camera_cadence.py --pans` now prints the on-screen speed (px per ms of the frame's present gap, its change from frame
to frame and from the local speed) and the game dt against the gap (and the next three gaps: which present the game's
step follows).

Our present returns are not the display: on a fixed 60 Hz display (Fifo, every frame one refresh apart, steps even to
0.005 px) the present-return gaps vary 16.47-16.87 ms, so the speed column shows 2.6 % p99 that is not on screen
[run 23:50]; at 237 the same +-0.2 ms would be ~5 %. So the 237 runs record PresentMon (`presentmon-capture.ps1 -Qpc`:
CPU start as QPC ticks, `msUntilDisplayed`, the present mode, ~"Hardware: Independent Flip" at 237 in an earlier
capture) and `camera_cadence.py --pans --presentmon <csv>` joins each frame to its PresentMon present by time (the
trace's `start` row is QPC-based) and uses the displayed gaps. Checked on a synthetic CSV built from a past trace: every
frame matched, the planted 0.2 ms lead recovered.

Runs (each needs the user's go; one change per launch):
1. **Before**: dev build, `present_frame_trace=1`, `GOW3_STALE_DETECT=2` (the View buffers), `GOW3_DT_BANK=0`; 237 cap,
   G-Sync, Reflex, VSync off in game, `present_low_priority=1`, nothing in the background (VLC: queue-priority's
   pitfall); PresentMon `-Qpc` for the length of the pans (it relaunches itself elevated: a UAC prompt, then click back
   into the game in the delay). The user's keyboard pans at three speeds, as at 60 Hz. ~450 MB of View data for 5 min
   (293 MB for 13 min at 60). The trace's own cost at 237 is in both runs alike: the A/B is relative.
   Gives: the real frame-start wobble at 237, the displayed gaps' evenness, and the raw step's on-screen speed.
2. **After**: the same with `GOW3_DT_BANK=2` (once built).
If the before-run's displayed gaps are as uneven as the frame starts, smoothing cannot make the screen even and the
present-gap option (section 3) moves up.

## 5a. The before run (2026-12-04 23:29) [run]

Dev exe 2026-12-02 23:05, trace flip-trace-20261204-232929 (+ views), PresentMon `pm-dtbank-vrr-before.csv` (302-411 s,
25,231 presents, all "Hardware: Independent Flip", 0 dropped, all matched to trace frames: PresentMon's CPU start is
+0.056 ms after our present stamp, NVIDIA's DXGI layer presenting after `vkQueuePresentKHR` returns). 237 cap, Reflex
(4,219 us), G-Sync, Mailbox, bank off. The user's keyboard pans: slow 302-328 s (2.7 px/ms at the screen centre),
middle 340-374 (6.7), fast 384-408 (10.8). The user: dev overhead lowers the 0.1 % lows.

- **GPU-bound at the cap**: PresentMon GPU active 4.303 ms median (sd 0.174) against the cap's 4.219; presents 4.270
  ms (~234 FPS, just under the cap: the case the whole-period bank cannot handle). Each frame is shown when the GPU
  finishes it (displayed minus render complete 0.052 ms median), so displayed gaps follow the GPU's completion gaps
  (correlation 0.81): displayed gap sd 0.19-0.21 ms (4.5-4.9 %), p1-p99 3.89-4.85 ms; our present gaps 4.14-4.74.
- **Game dt** p1-p99 3.71-4.96 ms (sd 0.25-0.26), uncorrelated with the displayed gaps (0.06-0.16 for the same and the
  next 3 frames). 10 frames in 21,172 (5.7 a minute) took a ~7.2 ms step followed by ~2.4 ms while their displayed gap
  stayed 4.2: a 1.7x jump then a 0.57x one on screen.
- **On-screen speed** (px / displayed gap), per pan: frames more than 5 % off the local speed 41-43 %; change frame to
  frame p99 30-33 %, max 109-128 %.
- **Counterfactual on the same frames** (`research/tools/models/dt_bank_vrr_counterfactual.py`: the smoothed loop run
  on the measured game dt, the step scaled by out / dt):

  | Pan | Now: > 5 % off / change p99 / max | Smoothed bank | Constant step | Ideal (step = displayed gap) |
  |---|---|---|---|---|
  | slow | 43.2 % / 32.6 % / 109 % | 21.4 % / 19.6 % / 65 % | 21.5 % / 19.8 % / 66 % | 0 |
  | middle | 43.0 % / 32.0 % / 128 % | 20.8 % / 19.8 % / 52 % | 20.5 % / 19.7 % / 36 % | 0 |
  | fast | 41.3 % / 30.2 % / 110 % | 20.2 % / 19.3 % / 33 % | 19.9 % / 19.4 % / 33 % | 0 |

  The smoothed bank halves the uneven frames and removes the 7 ms jumps; the other half is the display's own
  unevenness (GPU completion times), which no time step chosen at the frame start can follow. Making the screen even
  needs the displayed gaps even: GPU headroom under the cap and / or flips held to their slots after the GPU finishes
  [inferred; not designed]. Whether the release build holds the cap at this spot (dev overhead) is unmeasured: a
  release run with PresentMon only (`-Qpc` not needed) answers it.

## 5b. Before / after back to back, background quiet (2026-12-05) [run]

The same conditions as 5a (237 cap, Reflex, G-Sync, Mailbox, HDR10), VS Code settled (5a's successor runs found a hung
VS Code extension giving 10 Hz blips, card present/queue-priority), the user's keyboard pans at three speeds:
- release, bank off, PresentMon only (`pm-dtbank-vrr-release-off.csv`, 00:44, 116 s);
- dev, bank off (`flip-trace-20261205-004634`, `pm-dtbank-vrr-before2.csv`);
- dev, `GOW3_DT_BANK=2` (exe 2026-12-04 23:46, `flip-trace-20261205-005304`, `pm-dtbank-vrr-after.csv`). Exit summary:
  68,854 frames, 99.9 % smoothed, 42 raw (loads / pauses), 79 re-locks (the state-change lines: around loads).

| Per pan (slow / middle / fast; the 1-2 s pans at the start left out) | Bank off (dev) | `=2` (dev) |
|---|---|---|
| Game dt p1-p99 (ms), max | 3.70-5.00, max 7.0-7.4 (the 7 ms / 2 ms pairs) | 4.17-4.64, max 4.8 |
| Rendered step more than 5 % off the local speed (frames) | 28-32 % | 0 |
| Rendered step change frame to frame, p99 / max (px, fast pan) | 12.1 / 33.3 | 0.44 / 1.19 |
| On-screen speed (px / PresentMon displayed gap): frames > 5 % off | 37-38 % | 13-14 % |
| On-screen speed change frame to frame p99 / max | 30-31 % / 46-127 % | 19 % / 36-65 % |
| Game dt against the displayed gap: correlation | 0.34-0.41 | 0.58-0.68 |

- The rendered steps are even (as `=1` at fixed 60 Hz); the on-screen judder fell to about a third, better than the
  model's half (5a), because the smoothed rate also follows the slow drift of the frame rate (the correlation).
- What is left is the display's own gaps: GPU-bound at this spot in **release too** (release GPU active 4.295 ms
  against the cap's 4.219, ~234 FPS; displayed gap sd 0.225 ms, p1-p99 3.87-4.86, the same as the dev runs). Frames
  show when the GPU finishes them, so GPU frame-time variation reaches the screen. Candidates [inferred, not designed]:
  GPU headroom under the cap (a lower cap or lighter settings at such spots), or holding flips to their slots.
- The user's run-to-run impression of the after run: (to ask).

## 6. Plan

1. Tools (done 2026-12-03): camera_cadence on-screen speed and `--presentmon`; presentmon-capture `-Qpc`; the model.
2. The before run (done 2026-12-04 23:29, section 5a).
3. Build `GOW3_DT_BANK=2` (fix built 2026-12-04 23:46, release and dev: `medievil_dt_smooth_step` in
   src/dt_bank_hook.h, dt-bank-test cases from the model, the exit summary through runtime_dt_bank_report). The
   counterfactual on the before run with the corrected loop: 19.8-21.2 % of frames more than 5 % off (raw 41-43 %).
4. A release run with PresentMon only (displayed-gap evenness and GPU headroom in normal play: the dev build was
   GPU-bound in a view that holds the cap in release, the user). Run 2026-12-05 00:00 (`pm-dtbank-vrr-release-off.csv`,
   200 s, recorded with the before run's tag, which overwrote that run's PresentMon file; the before run's figures in 5a
   were taken first): **disturbed**, not used: VS Code hung in extension start-up (interrupts 2-4 %, the user) gave
   bursts of ~0.7 ms longer frames 100 ms apart (card present/queue-priority). Its figures for the record: GPU active
   4.336 ms median against the cap's 4.219, displayed gap sd 0.236 ms. To repeat with the background quiet. The before
   run's flip trace shows no 10 Hz pattern beyond chance (dev spikes 8.6 a second), but whether VS Code was already
   busy then is unknown: repeat the before and after runs back to back. The after run (dev, `GOW3_DT_BANK=2`, the same pans,
   PresentMon -Qpc), then release with the bank on. Then the Deck (VRR off, uncapped or 60/30): whether `=2` or `=1` fits there.
