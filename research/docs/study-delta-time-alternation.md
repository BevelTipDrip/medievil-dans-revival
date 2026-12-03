# Study: why the camera's step can alternate ~2:1 per frame at an even 60 (issue #5, 2026-12-02)

A research pass (read-only; existing traces) after the user's recording `Base Profile 2026.12.01 - 23.47.21.09.mp4`:
at a steady 60 FPS (0.1% low 59.6), panning at a fixed stick / keyboard speed, the background moved 3.2 / 1.7 px per
frame at 384 px wide (about 32 / 17 px at 4K), alternating every frame (1.9:1) for the whole pan (made before display
lock, with vsync-pace and Reflex's interval). Tags: measured = run on traces; code = read; inferred = reasoning.

## Facts

- The game's DeltaTime follows our pipeline: dt(k) against the release gap of flip k-4 r = +1.00 (trace 210807), stage
  A `irq`(k-4) +0.96, `submit`(k-3) +0.95, `presented`(k-5) +0.96 [measured]. So dt alternates only if one of our gates
  does; even presents prove nothing (display lock's queue absorbs it).
- Even-paced run 230638 (scripted intro pan, 27-58 s): dt odd / even 16.669 / 16.667, variation 0.01, dt sd 0.56 ms
  with lag-1 autocorrelation -0.50 (independent jitter of when the time is sampled, no parity) [measured].
- View buffer fields: GameTime 2120, RealTime 2124 (previous frame's 2072 / 2076); TranslatedWorldToView at 128 (no TAA
  jitter: use it for yaw); WorldToClip at 64 carries the jitter (TemporalAAJitter at 1888, a 14-frame cycle, x steps
  -0.25 / +0.5 / -0.63 / +0.5 render px; yaw from it zigzags +-0.02 deg) [measured].
- The statue orbit in the fly-in (230638, 32.7-34.5 s): distant scenery jitters sd 2.5 px (up to +-6 px) at 4K,
  correlation +0.84 with dt minus the previous frame's dt (dt sd 0.26 ms): the camera moves by this frame's dt and turns
  by mostly the previous frame's (0.26 / 0.76), and in an orbit the two nearly cancel for far scenery, magnifying
  ~3-4 px per 0.1 ms of dt change [measured, the main session].

## Mechanisms, ranked

1. **Two-frame bursts in the pipeline reaching the game's frame gate** (best fit) [measured + inferred].
   - Trace 020821 (display lock 2 baseline, deck switches on, FIFO 60 Hz): from ~162 s the whole chain alternates:
     submit 21.5-22.6 / 10.7-12.1 ms (1.9-2.0:1, the user's ratio), stage A irq 10.4-11.4 / 22.0-22.7, stage B queued
     28.6-29.4 / 4.2-4.6, release / presented ~20 / 13; then 29 / 4.4 pairs to the end.
   - Trace 021708 (display lock 1): ~150-510 s stage B (`queued`) alternates 9.1-10.3 / 23.2-24.2 ms while submit,
     stage A, release and presents stay even: the pair rhythm upstream of the present, not reaching the game.
   - Path [inferred]: up to 2 frames of lead in three places (GOW3_EARLY_FRAME_EOP's lead, decode pacing's lead 2,
     GOW3_SUBMIT_AHEAD 2): with stage B in pairs its lag flips 1 / 2, the frame EOP label goes early on one frame and at
     stage B on the next, and the game's frame starts alternate.
   - Test: in a capture, which of submit / irq / queued / release gaps alternate first, and the lag rows +1 / +2;
     then one change per launch: early frame EOP off, then decode pacing off.
2. **The release slot drifting onto the vblank edge** (only without display lock 1): design-display-lock.md. Against:
   present calls would alternate too and RTSS's lows would drop.
3. **TAA jitter in the upscaled output**: per frame well under 1 px at 4K; cannot make the recording's 32 / 17 px
   alternation (the main session's check of the magnitudes). May add a shimmer to fine patterns at high FPS.
4. **A 2-cycle in the game's camera / controller logic with dt even** [inferred]: 30 Hz updates (study-npc-tick-rate.md),
   BP_CameraManager tick order, SetControlRotation feedback (study-camera-moves.md). Test: dt even but yaw (byte 128)
   alternating.
5. **Parity in when the game thread samples the time** (its 1 ms wait slices at guest+0x70df3a): small; 230638's jitter
   has no parity.

Ruled out: UE4's own limiter / smoothing (bSmoothFrameRate false; "Unlimited" = no caps), the time sources
(runtime_kernel.c: CLOCK_MONOTONIC / rdtsc, no rounding), pad / keyboard sampling (instantaneous state, the game
multiplies by dt), frame generation (not in the build).

## Next

A capture of a player-controlled pan at a steady 60 (dev build, GOW3_STALE_DETECT=2, GOW3_DISPLAY_LOCK=1, the frame
timing trace), with research/tools/mouse_pan.py's constant-rate mouse bursts as well as the stick and keyboard;
`camera_cadence.py <trace> [--pan-log <log>]` gives the odd / even of the game's dt, the yaw (byte 128) and each of our
stages. Not a candidate (the user, 2026-12-02): a fixed game time step (UE4 `-UseFixedTimeStep -FPS=60`): slows the
game down below the target frame rate and cannot work with VRR. The fix has to make the game's frame starts even.

## Published schemes (web research, 2026-12-02)

- **Time bank, whole refresh intervals** (the fit for a display-locked fixed refresh): Godot's `DeltaSmoother`
  (`main/main_timer_sync.cpp`, PR godotengine/godot#48390, 3.4; and #48555: take the time sample after the swap):
  leftover += measured delta; units = max(1, leftover / vsync_delta); leftover -= units * vsync_delta; return
  units * vsync_delta. On-time frames get exactly one interval, late ones whole multiples, the long-run sum equals wall
  time (no slow motion, no latency). Auto-off: VSync off, delta > 1 s or < 1 ms, measured FPS outside +-5 % of the
  estimate (VRR, unstable). Unreal's own: `UGenlockedFixedRateCustomTimeStep` ("quantized increments but keeping up
  with platform time"; `bForceSingleFrameDeltaTime` would be a fixed step). Croteam, "The Elusive Frame Timing" (Alen
  Ladavac, GDC 2018, slides media.gdcvault.com/gdc2018/presentations/Ladavac_Alen_ElusiveFrameTiming.pdf): the game
  must simulate the interval it will be displayed for; quantized steps with hysteresis via VK_GOOGLE_display_timing.
- **Presentation timestamps as DeltaTime**: Unity 2020.2 ("Fixing Time.deltaTime in Unity 2020.2 for smoother
  gameplay", 2020-10-01): the time sample sat at a varying distance from the render wait; DeltaTime now from
  presentation times (IDXGISwapChain::GetFrameStatistics).
- **UE4's own options**: bSmoothFrameRate is a tick-rate limiter, not a DeltaTime filter; -UseFixedTimeStep a fixed step
  (slow / fast motion: ruled out); r.GTSyncType 2 + rhi.SyncSlackMS start the game thread at a predicted vsync (on some
  consoles): if this PS4 build uses flip statistics, our emulated vblank / flip timestamps should report the fitted
  vblank times.
- **Where to apply it in UE4** [inferred]: the DeltaTime write in `UEngine::UpdateTimeAndHandleMaxTickRate`
  (`FApp::SetDeltaTime(CurrentTime - LastTime)`), with display lock's fitted period; not the guest clock exports (audio,
  timeouts read them). To find in the 01.02 eboot.
- **Mouse**: a 1 kHz mouse at 60 FPS gives 16 / 17 reports a frame (+-6 %, Blur Busters' polling / frame aliasing);
  remedy: cut the movement at evenly spaced times using the 1 ms batch timestamps, splitting the straddling batch
  (<= ~1 ms latency), and carry the remainder in output units (SDL: accumulate sub-pixel motion); smoothing windows
  cost 30-50 % of the window as latency (Photon Quantum KCC docs). Godot: buffered raw input, dispatched once a frame.
- **DeltaTimeSmoother** (github.com/Flassari/DeltaTimeSmootherPlugin, MIT, Ari Arnbjoernsson 2026; "a workaround for
  r.GTSyncType=0 jitters"): hooks `FCoreDelegates::OnSamplingInput`, i.e. right after UpdateTimeAndHandleMaxTickRate
  sets FApp::DeltaTime, before GEngine->Tick(), and rewrites FApp::DeltaTime only (CurrentTime left alone: CurrentTime -
  LastTime then differs from DeltaTime; clamping hitches would drift audio, which runs on its own clock). Algorithm: a
  10-entry FIFO that outputs the oldest delta; "absorb" mode averages an older long entry with the newer shorter ones
  ("newer shorter deltas pay the debt of older hitches"), conserving the buffer's total (game time trails real time by
  about the buffer's ~10 frames, a constant offset); >= 0.07 s: 10 frames of mean averaging; >= 0.1 s passed through.
  Target seeded once from the display's max refresh / sync interval (not measured); active only with VSync on; no VRR
  handling. Talk: "A Frame's Life" (Unreal Fest Chicago 2026). For the port: confirms the hook point (our detour at the
  DeltaTime store, 0x2752b0d); its averaging suits modes without a fixed pace (VRR uncapped, GPU-bound below a cap),
  where the time bank in whole P steps aside.
