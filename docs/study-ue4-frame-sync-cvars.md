# UE4 frame-sync settings and periodic work (issue #5 follow-up, 2026-12-03)

The question (the user): what do `r.OneFrameThreadLag`, `r.GTSyncType`, `rhi.SyncSlackMS` and `bSmoothFrameRate` do in
this UE 4.21 build, and does periodic background work (timers, UDP messaging, GC sweeps) disturb the game's frame
starts? Static analysis of the 01.02 eboot and the paks' ini files, a web study of the 4.21.2 source (a public mirror,
Niluk93/UETestbed; excerpts kept outside git in `D:\MediEvil-archive\ue421-source-excerpts`), and the 2026-12-02
23:24 run (trace flip-trace-20261202-232436). Tags: [eboot] seen in the 01.02 code, [ini] the paks, [source] 4.21.2
engine source, [run] measured, [inferred].

## Summary

- All four exist in the build and run at engine defaults: `r.GTSyncType` 0, `r.OneFrameThreadLag` 1,
  `rhi.SyncSlackMS` 10, `bSmoothFrameRate` False. No ini sets the first three; the game's own `r.GTSyncType` setter is
  never called.
- None of them filters DeltaTime. With the DeltaTime bank (card ue4/dt-bank) the camera's time step is already even;
  what these settings can still change is latency (how far the game thread runs ahead of the screen) and when frames
  start.
- `r.GTSyncType=2` would start each game frame at a time computed from the flips our runtime reports (the PS4 flip
  event and its vblank time), assuming 60 Hz. Whether our emulated flip times fit is the first thing to check.
- Periodic work: UDP messaging never starts; GC runs every 61.1 s of game time. Over 285 s of pans at 60 FPS no game
  frame start came later than 17.37 ms after the one before [run].

## 1. What the build has

| Setting | Registered [eboot] | Value used | Readers [eboot] |
|---|---|---|---|
| `r.OneFrameThreadLag` | 0x27918cc, int, default 1 (help: "Whether to allow the rendering thread to lag one frame behind the game thread") | 1 (no ini) [ini] | `FEngineLoop::Tick` (0xd7b0) looks it up by name (0xf3fe) for `FFrameEndSync::Sync` |
| `r.GTSyncType` | 0xfc5a6e, int, default 0; object 0x5b3c530 | 0 (no ini) [ini] | `FRenderCommandFence::BeginFence` (0xfacf60, reads it at 0xfad00c, then `r.VSync`) |
| `rhi.SyncSlackMS` | 0xfa9529, float, default 10.0; object 0x5b3bfc0 | 10 (no ini) | the flip-offset code (0xf97182: `rhi.SyncInterval` x 16.66 ms, minus the slack) |
| `rhi.SyncAllowEarlyKick`, `rhi.SyncInterval`, `g.TimeToBlockOnRenderFence`, `Engine.DoAsyncLoadingWhileWaitingForVSync` | present (UTF-16 names 0x3cec2b8, 0x3cebef6, 0x3ced51c, 0x3e66564) | defaults | - |
| `bSmoothFrameRate` | config property | False: `OVERBITE/Config/DefaultEngine.ini`, `Engine/Config/PS4/PS4Engine.ini` (BaseEngine.ini says true, 22-62) | `UEngine::GetMaxTickRate` |

- The game has a static function that sets `r.GTSyncType` to its argument with `ECVF_SetByCode` (0x20bc3e0, next to
  the `GameUserSettings` / `r.Vsync` strings) but nothing calls, jumps to or stores it [eboot]: the value is never
  changed at run time. A config value we write would hold.
- `r.VSync=1` in `PS4Engine.ini` [ini]: the guest always believes VSync is on (the host's VSync setting is ours), so
  GTSyncType 1 and 2 would not be dropped to 0 (BeginFence drops them when `r.VSync` is 0) [source].
- Threads [run log]: the game creates `RHIFrameOffsetThread` and `RHIFrameFlipThread` at boot whatever the mode (the
  research of 2026-11 saw the offset thread wait on video-out event idents 6 and 7 every frame). No UDP messaging
  thread (`FUdpMessageProcessor`, `FUdpMessageBeacon`) exists, though the plugin and its tests are compiled in
  (Patch2 build, a non-shipping configuration).

## 2. How they work in 4.21 [source]

- **Frame order** (`FEngineLoop::Tick`): ... RHI tick, `GFrameCounter++`, `FFrameEndSync::Sync(r.OneFrameThreadLag != 0)`,
  pending-cleanup deletes, `FTicker::GetCoreTicker().Tick` (HTTP, online, analytics), thread-manager tick, deferred
  commands; the next Tick starts with `UpdateTimeAndHandleMaxTickRate` (DeltaTime = wall time since the last one).
  Anything between the frame-end wait and the next time sample moves the frame start (the bank evens out the
  DeltaTime it causes).
- **`FFrameEndSync::Sync`**: begins this frame's fence, runs game-thread tasks, and waits for the fence of the frame
  before (lag 1) or of this frame (lag 0). While waiting it may run async loading up to 5 times
  (`Engine.DoAsyncLoadingWhileWaitingForVSync`, default 1, each slice `s.AsyncLoadingTimeLimit` / 5): a source of uneven
  frame starts while streaming [inferred]. The wait polls in 1 ms steps (`g.TimeToBlockOnRenderFence`).
- **`r.GTSyncType`** (4.19's "Low Input Latency Frame Syncing", PS4 and Xbox One): 0, the fence completes when the
  render thread reaches it; 1, when the RHI thread does (after the frame's present is submitted); 2, when the GPU
  flips that present (`RHICompleteGraphEventOnFlip(GRHIPresentCounter - 1)`).
- **Flip tracking** (RHIUtilities.cpp): `RHIFrameOffsetThread` loops on `RHIWaitForFlip` (on PS4 [inferred]: the
  video-out flip event, its flip argument and vblank time), sleeps until vblank + `rhi.SyncInterval` / 60 s -
  `rhi.SyncSlackMS`, and publishes the next present index; `RHIFrameFlipThread` then completes the fences up to it. A
  missed flip with `rhi.SyncAllowEarlyKick` 1 lets the next frame start anyway. **The 60 Hz is a constant** in this
  code.
- **`bSmoothFrameRate` / `t.MaxFPS`**: only sleep in `UpdateTimeAndHandleMaxTickRate` (wait minus 2 ms, then spin);
  DeltaTime is not filtered. Only the fixed time step, `bUseFixedFrameRate`, the `MaxDeltaTime` clamp and a custom time
  step change it.
- **GC**: `gc.TimeBetweenPurgingPendingKillObjects` 61.1 [ini] counts game time (FApp::DeltaTime, so the bank sets its
  clock), on the game thread at the end of `UWorld::Tick`, skipped while async loading runs. Marking in one frame;
  BeginDestroy incremental (2 ms a frame). `s.ForceGCAfterLevelStreamedOut` 1: a full GC after a level streams out
  (a hitch by design). Shipping keeps all of it.
- **UDP messaging**: only with `-messaging` in a game build (none in this port's command line).

## 3. What this means for the port

- **Even time step**: done by the bank. None of these settings would do it.
- **Latency**: with lag 1 and mode 0 the game thread may run up to a frame ahead of the render thread, which runs ahead
  of the GPU and our present pipeline. Mode 1 holds the game until the RHI thread has submitted the frame before; mode 2
  until it has been shown (minus the slack). Lag 0 waits for this frame's own fence: one frame less, but no overlap of
  game and render work (riskier on the Deck at 15 W).
- **Mode 2 depends on our video-out emulation** [inferred]: the offset thread's wake is computed from the flip's vblank
  time as we report it, plus a fixed 16.67 ms. Our runtime tells the guest about vblanks at the present tick ("VideoOut:
  vblank 960 Hz") and completes flips on its own schedule; at caps above 60 the fixed 16.67 ms is wrong. Before any run:
  read what our flip event and `sceVideoOutGetFlipStatus` report (flip argument, process time / tsc, vblank count) and
  whether display lock's grid could feed them.
- **Streaming**: `Engine.DoAsyncLoadingWhileWaitingForVSync 0` and `s.ForceGCAfterLevelStreamedOut 0` are candidates for
  hitches at level streaming (the latter already listed in notes-ue4-cvars-framedsc.md item 6); measure with the frame
  trace at a streaming boundary.

## 4. Measured: periodic work in the 2026-12-02 23:24 run [run]

Over the keyboard pans (460-745 s, 17,100 frames; fixed 60 Hz, Mailbox with a 60 cap, display lock, the bank on): the
game's submit gap p50 16.668 ms, p99 17.03, p99.9 17.17, max 17.37; presents max 17.08 ms. No frame-start spike at the
GC period or elsewhere. Heavier scenes, higher caps and streaming were not covered.

## 5. Candidate tests (not run; each needs the user's go, one change per launch)

Via `GOW3_UE4_CVARS` (the override pak's `[SystemSettings]`), the frame trace on, the bank on, fixed 60 Hz, VSync on:
1. `r.GTSyncType=1`: game frame starts against present times (the submit-to-present lead in the flip trace), FPS and
   lows in a heavy scene.
2. `r.OneFrameThreadLag=0`: the same, plus the Deck at 15 W.
3. `r.GTSyncType=2` only after the flip-report check in section 3 (with `rhi.SyncSlackMS` 10, then lower).
4. `Engine.DoAsyncLoadingWhileWaitingForVSync=0` at a streaming boundary.

A latency figure needs a measure first: the flip trace gives the game's submit to our present per frame, not input to
photon.
