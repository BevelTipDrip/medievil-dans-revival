---
id: dt-bank
title: "DeltaTime bank (GOW3_DT_BANK, issue #5 fix B): the game's time step in whole paced periods (=1, fixed refresh) or smoothed at the rate the game runs (=2, VRR), the remainder carried"
digest: The wrapper runs the game's tick first and only replaces FApp::DeltaTime; needs a pace P (raw dt uncapped); 01.02 only; default on (=2 with VRR, =1 without).
area: ue4
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits: []
files:
  - src/dt_bank_hook.h
  - src/runtime_dt_bank.c
  - src/runtime_dt_bank.h
  - src/probe.c
  - src/runtime.c
  - src/runtime.h
  - gpu/shim/gow3gpu.cpp
  - research/tools/models/dt_bank_vrr_sim.py
  - gpu/gow3gpu.h
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - gpu/CMakeLists.txt
  - tests/test_dt_bank.c
symbols:
  - medievil_dt_bank_builds
  - medievil_dt_bank_find
  - medievil_dt_bank_check
  - medievil_dt_bank_build_stub
  - medievil_dt_bank_step
  - medievil_dt_smooth_step
  - runtime_dt_bank_report
  - install_dt_bank
  - runtime_dt_bank_tick
  - runtime_dt_bank_start
  - gow3gpu_paced_period_s
  - g_paced_period_ns
switches:
  - GOW3_DT_BANK
  - perf_dt_bank
tests:
  - dt-bank-test
docs:
  - study-delta-time-alternation.md
  - study-camera-dt-path.md
  - design-display-lock.md
  - design-dt-bank-vrr.md
depends_on:
  - "[[display-lock]]"
  - "[[vsync-pace]]"
  - "[[precise-limiter]]"
related:
  - "[[camera-moves]]"
  - "[[stale-detect]]"
  - "[[reflex]]"
checked:
---
## What it does

UE4's `FApp::DeltaTime` is the time between two game-thread frame starts (`UEngine::UpdateTimeAndHandleMaxTickRate`,
called by `FEngineLoop::Tick`). Frame starts wobble by up to ~1 ms around their paced slot even when every frame is
shown exactly one refresh apart (fixed 60 Hz, display lock, run 2026-12-02: game dt 15.8-17.8 ms), and the camera
moves by that measured dt: a pan steps up to ~6 % unevenly on a perfectly even display. The movement should follow
the frames as they are shown.

With `GOW3_DT_BANK=1`, `FEngineLoop::Tick`'s call (01.02 image 0xd8b4, `call rel32`) goes to a 12-byte stub
(`movabs rax, wrapper; jmp rax`); the host wrapper `runtime_dt_bank_tick` runs the game's function unchanged, then
replaces `FApp::DeltaTime` (0x5601640) with the bank's value (Godot's DeltaSmoother scheme, UE's
GenlockedFixedRate idea, with the port's known pace):

- Each measured dt goes into the bank; the frame gets `round(bank / P)` whole periods (at least one); the remainder
  stays. A frame on its pace gets exactly P; a frame shown a refresh late gets 2P; game time keeps up with real time
  (no slow motion, no added latency).
- P (`gow3gpu_paced_period_s`, published by the present thread): display lock's fitted frame period (refreshes per
  frame x the fitted vblank period) while it locks; otherwise the limiter's period (a cap, including VRR with a cap,
  and vsync-pace's refresh period); otherwise Reflex's interval; else 0.
- Raw dt passes (and the bank is emptied) when P = 0 (uncapped), around a load / pause / hitch (dt outside
  P/4 .. 4P), and while the game does not hold the pace (an exponential average of dt, ~20 frames, starting at P,
  more than 5 % off P: GPU-bound under a cap). A pace change of more than 1 % starts again.
- `FApp::CurrentTime` is left alone (as Epic's DeltaTimeSmoother plugin does).

With `GOW3_DT_BANK=2` (the smoothed bank, for VRR: design-dt-bank-vrr.md), the same hook gives each frame the rate the
game runs at, the remainder carried: x = bank + dt - rate; out = rate + x / 16 (within rate / 2 .. 2 rate); bank +=
dt - out; rate += x / 128; an 8-frame average of dt more than 10 % from the rate re-locks the rate to it; dt outside
rate / 4 .. 4 rate passes raw (bank emptied), four in a row restart the loop at the new frame time. The rate starts at
P when there is one, else at the first dt. No whole periods: under VRR a frame is shown when presented, and a game a
fraction under its cap got doubled steps from `=1` (model: 18 in 6,000 frames at 0.3 % under).

Log: "DeltaTime bank: on (GOW3_DT_BANK=1; game build 01.02; ...)" or "off" / "unavailable" with the reason at start; "DeltaTime bank: held to the pace (pace 16.667 ms, this frame ...)"
and the other states on each change (first 20, then powers of two); a summary at exit ("N frames, M held ...";
`=2`: "DeltaTime bank (smoothed): N frames, M smoothed, K raw, R re-locks ..."), printed by runtime_dt_bank_report from
the window-close path and runtime_report (it was atexit, which the game's exit path skips).

## Invariants

- The site table is checked byte for byte before patching (call bytes, rel32 target, the function's prologue, the
  `lea r12, [rip + DeltaTime]` and the normal branch's store); any difference leaves the game unpatched with the
  reason logged. 01.02 only (01.00 not analysed).
- The wrapper calls the original first: every branch of the game's function (its own limiter, fixed-step and
  benchmark branches, clamps) still runs; only the stored DeltaTime changes.
- Off (default): no stub, no code on any path; `g_paced_period_ns` is one relaxed store per present-thread frame.
- Held frames total the measured time to within one period (test: 6,000 jittered frames; a period 0.01 % short gives
  one doubled frame per ~5,000).

## Interactions

- display-lock: supplies P on a fixed display (its fitted grid, refreshes per frame).
- vsync-pace / precise-limiter: supply P without display lock (the limiter's slot period).
- reflex: its interval is P when Reflex paces and nothing else does.
- camera-moves: the camera hooks read the same DeltaTime; the camera's own one-frame-behind yaw (study-camera-dt-path)
  is not changed by this.

## History and pitfalls

- 2026-12-02: built after the user rejected a fixed time step ("slowdowns below the target frame rate are
  undesirable, and incompatible with any VRR") and asked that camera movement follow delivered frames. The test's
  first jitter model (independent noise per interval) wandered like a random walk and broke the bank; real paced
  frame starts carry the noise on the start time, so the errors cancel. The average first started at the first
  measured dt, which kept the bank off for several frames after every hitch; it starts at P now.
- Next if needed: an averaging fallback for unpaced modes (Epic's plugin); mouse counts per frame (Raw Input thread)
  are a separate unevenness.

## Evidence

- Fix built 2026-12-02 23:05 (release and dev); dt-bank-test passes (bank cases, stub bytes, the site table on
  out/eboot.elf 01.02). Not run yet: fixed 60 Hz with display lock (mouse_pan, keyboard and stick pans; camera_cadence
  pixel steps per frame against the run without), then G-Sync with the 237 cap. (overturned 2026-12-02: the 60 Hz
  runs 23:24 and 23:50 below; G-Sync with the 237 cap ran with `=2` on 2026-12-05.)
- Run 2026-12-02 23:24 (build 23:05 `44c3e7e` dev, trace flip-trace-20261202-232436, fixed 60 Hz, started on
  VSync on (Fifo), switched in game to VSync off (Mailbox) with a 60 FPS cap; Precise, display lock 1, GOW3_DT_BANK=1; the user's keyboard pans at three speeds; `camera_cadence.py --pans`, 3840 px
  at the screen centre). Game dt one value through every pan (16.663 ms as read from View.GameTime, a float32: its
  step at ~600 s is 61 us) while the game's submit gap still varies 16.30-17.04 ms (p1-p99).
  Slow pan (479-647 s, 10,080 frames, 44.87 px a frame), middle (662-709 s, 112 px) and fast (721-744 s, 180 px):
  step change frame to frame max 0.009 px, 0 frames off the local speed. (Three still frames at 474.85 and 478.06-478.08 s
  are the user's direction reversals; --pans now splits pans there.) The user saw a couple of skips: not in the rendered
  steps nor the presents (all one refresh apart; display lock's 14 misses all in the first ~70 s): Mailbox with a whole
  60 FPS cap against 59.997 Hz drops a frame on the display side, which the trace cannot see. VSync-on run next.
- Run 2026-12-02 23:50 (same build, trace flip-trace-20261202-235038; VSync on (Fifo), limiter at the display's refresh
  59.995 FPS, display lock 1, the bank on; pace 16.665-16.667 ms): four keyboard pans (89.8, 44.9, 44.9 and 98.8 px a
  frame; 37-80 s each, 13,448 frames): step change frame to frame max 0.011 px, 0 frames off the local speed, game dt one
  value while the submit gap varied 16.28-17.06 ms (p1-p99), every present one refresh apart. Display lock's misses
  (20 logged) all before frame 5,077 (~85 s, before the first pan).
  Without the bank (run 21:17, trace flip-trace-20261202-211733, VSync off, presents equally even at 16.668 ms) the same
  slow speed (44.4 px a frame): game dt 16.1-17.3 ms, step change p99 2.8-3.1 px, max 3.5-4.2 px, 57-273 frames per pan
  more than 1 px off the local speed. The exit summary line did not print (atexit not run on the game's exit path).
- 2026-12-04 / 05: `=2`, the smoothed bank, after the VRR before run (design-dt-bank-vrr.md section 5a: dev, 237 cap,
  G-Sync, GPU-bound just under the cap; on-screen speed 41-43 % of frames more than 5 % off; the smoothed loop on the
  same game dt 20-21 %, the rest the display's own gaps). The unit test found the first form's rate settling 1/16 below
  the true frame time (the bank held the current dt when corrected), 6 % from the re-lock threshold: now corrected on
  x = bank + dt - rate. Fix built 2026-12-04 23:46 (release and dev); dt-bank-test passes (whole periods, smoothed: on
  the cap, 0.3 % under, 237 -> 180, a hitch, a 4x drop, no pace; the 01.02 site table). Not run yet: the after run (dev,
  the same pans, PresentMon -Qpc), then release. (overturned 2026-12-05: the dev after run, `=2` run 00:53
  below.)
- `=2` run 2026-12-05 00:53 (dev exe 2026-12-04 23:46, flip-trace-20261205-005304, PresentMon pm-dtbank-vrr-after.csv;
  237 cap, Reflex, G-Sync, Mailbox, HDR10; against the bank-off dev run 00:46 back to back; design-dt-bank-vrr.md 5b):
  game dt 4.17-4.64 ms p1-p99 (off: 3.70-5.00, 7 ms jumps); rendered steps 0 frames more than 5 % off the local speed
  (off: 28-32 %); on-screen speed against PresentMon's displayed gaps 13-14 % of frames more than 5 % off (off: 37-38 %),
  the rest the display's own gaps (GPU-bound at this spot, release too). Exit summary printed (window close).
- 2026-12-06: on by default (the user): launcher Performance patch "Even camera motion" (`perf_dt_bank`, medievil.ini,
  default 1); run.py (graphics_options.perf_environment) sets `GOW3_DT_BANK=2` when `display_vrr` is on (the default)
  and `1` when off; `perf_dt_bank=0` patches nothing; a `GOW3_DT_BANK` in extra-env.txt still wins. Tests:
  test_launcher_controls, test_deck_preset (the Deck preset, fixed 60 Hz: mode 1).
