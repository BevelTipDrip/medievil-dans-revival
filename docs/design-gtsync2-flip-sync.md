# r.GTSyncType=2 above 60 Hz: design (branch gtsync2-flip-sync, 2026-12-03)

Goal: UE4's own low-latency frame sync (4.19 "Low Input Latency Frame Syncing", PS4 / Xbox One) working at any frame
rate on any GPU: the game thread starts each frame a set time before the frame is due on screen. Reflex does this
on NVIDIA only; this would be the vendor-neutral path (AMD, Intel, the Deck). Background: study-ue4-frame-sync-cvars.md
(the cvars, defaults, the 4.21 source; excerpts in `D:\MediEvil-archive\ue421-source-excerpts`). Status: design; no
code. Tags: [eboot] 01.02 code, [source] UE 4.21.2, [repo] this port's code, [inferred].

## 1. How mode 2 times the game [source, eboot]

- `FRenderCommandFence::BeginFence` (0xfacf60): with `r.GTSyncType` 2 and the guest's `r.VSync` 1 (always, PS4Engine.ini),
  the end-of-frame fence completes on a flip: `RHICompleteGraphEventOnFlip(GRHIPresentCounter - 1)`.
- `FRHIFrameOffsetThread::Run` (0xf97100, thread "RHIFrameOffsetThread"): waits for a flip (`RHIWaitForFlip(-1)`, the
  PS4 renderer's), sleeps until `VBlankTime + SyncInterval x (1/60) - rhi.SyncSlackMS`, then publishes the next
  present index with those shifted times.
- `FRHIFrameFlipTrackingRunnable::Run` (0xf87920, "RHIFrameFlipThread"): waits on that with a timeout of
  `SyncInterval x 1.02 / 60` past the last flip; completes the fences up to the flipped index; on a timeout (a missed
  flip, `rhi.SyncAllowEarlyKick` 1) lets the next frame go anyway.

## 2. The 60 Hz constants [eboot]

| Constant | Address (image) | Users | Meaning |
|---|---|---|---|
| 1/60 = 0.016667 | 0x3ce2758 | 0xf9719a, 0xf971cd (both in 0xf97100, the offset thread; two inlined branches of the cvar read) | the frame period added to the flip's vblank time |
| 1.02/60 = 0.017 | 0x3ce2730 | 0xf879e9 (0xf87920, the flip tracker) | the missed-flip timeout |

Each constant has no other user. They sit in the read + execute segment (flags 5), so instead of writing them the three
readers' displacements point at two doubles in a host page (built; an aligned 8-byte store is atomic on x86), set
whenever the pace changes: P and 1.02 x P, with P the period the DeltaTime bank already
gets (`gow3gpu_paced_period_s`: display lock's fitted period, the limiter's, Reflex's interval). Never 0: unpaced (VRR
without a cap) would make the tracker's timeout 0 and its loop spin; use the recent frame time there. No instruction
patch needed. Site check as for the other hooks (the two vmulsd encodings, the constants' values).

`rhi.SyncSlackMS` (float, default 10, object 0x5b3bfc0, read in the offset thread) must scale too: 10 ms is more than two
frames at 237. Options: the launcher sets it from the cap (`GOW3_UE4_CVARS`, fixed per run), or the runtime writes the
cvar's value as a fraction of P (live). Start with the cvar.

## 3. The flip times our runtime reports [repo]

- `VideoOutDriver::CompleteFlip` (driver.cpp ~1435) fills `flip_status` (count, process_time, tsc, flip_arg) with the
  time it runs and triggers the flip event (`Flip | flip_arg << 16`).
- It runs at the end of `Flip()` (after our present is submitted: not when the frame is shown), or at submit time
  when the flip completes early (`SubmitFlipInternal`, `.completed = early`: the "Early frame end signals" switch,
  GOW3_EARLY_LABEL family, on in the user's setup), or for a dropped flip.
- Vblank events and `vblank_status` come from the present / vblank thread's tick (960 Hz by default), not the display.

For mode 2 the flip time must be when the frame reaches the screen: on a fixed display, the vblank display lock aimed
it at (its grid: known before the present); under VRR, the present's completion (the next scan-out starts then)
[inferred]. With early frame-end signals the guest needs the flip event early (that switch's purpose) but the
reported time must still be the display time: a separate "shown" stamp.

## 4. What the PS4 renderer reads [eboot, 2026-12-03]

Found through the import stubs (sceKernelWaitEqueue 0x3bf4bf0, sceVideoOutGetVblankStatus 0x3bf4c60,
sceVideoOutGetFlipStatus 0x3bf4c50; the only function calling all three):

- **`RHIWaitForFlip` = 0x69eaa0** (`FRHIFlipDetails* (FRHIFlipDetails* sret, renderer*, double timeout_s)`):
  1. `sceKernelWaitEqueue(renderer+0x1e0, ..., 1 event, timeout_s x 1e6 us or none if negative)`;
  2. `sceVideoOutGetVblankStatus(handle renderer+0x1d8)` and `sceVideoOutGetFlipStatus(handle)`;
  3. returns PresentIndex = flip status `flipArg` (0 if -1), FlipTime = flip status `processTime` x 1e-6,
     VBlankTime = vblank status `processTime` x 1e-6 if it is not later than the flip's, else the one remembered at
     renderer+0x1e8 (the last vblank at or before a flip).
- **The queue it waits on** (set up at 0x688790): `sceVideoOutAddFlipEvent` and `sceVideoOutAddVblankEvent` on
  renderer+0x1e0, plus a user event 0x1000 (0x69ec10 / 0x69ec30 trigger it: `RHISignalFlipEvent`, shutdown). A second
  vblank event goes to renderer+0x580 (another waiter).

So in our port: the wait returns on every vblank tick (960 Hz by default) as well as on flips; the offset thread then
recomputes and republishes about 960 times a second; FlipTime is when we completed the flip (after the present is
submitted, or at queue time with early frame-end signals), and VBlankTime is our last tick before that, not the
display's vblank.

## 4a. Design choice: hook `RHIWaitForFlip` instead of changing the video-out emulation

Changing the flip / vblank reports for everyone (section 3) would touch what the rest of the game sees (the 960 Hz tick
exists for the game's own vblank-driven pacing; early frame-end signals exist to free the game sooner). Mode 2 reads the
display only through 0x69eaa0, so replace that one function (an entry stub as for the DeltaTime bank, behind a switch):

- the host wrapper waits for our "frame shown" signal (or the timeout, or the shutdown user event's equivalent);
- returns PresentIndex = the shown frame's flip argument, FlipTime = VBlankTime = when it is shown, in the guest's
  process-time seconds: on a fixed display the vblank display lock released it for (its grid), under VRR the present's
  completion [inferred: scan-out starts then];
- wakes once per shown frame (no 960 Hz churn).

Checks before building (done 2026-12-03):
1. **Clock** [eboot, repo]: both flip threads take `FPlatformTime::Seconds()` from sceKernelGetProcessTimeCounter (ns);
   the renderer's flip / vblank times are sceKernelGetProcessTime (us). In runtime_kernel.c both count CLOCK_MONOTONIC
   from the same `process_start`, and the GPU library's shim (gpu/shim/gow3gpu.cpp:248-249) calls the same two
   functions. One clock.
2. **Flip argument** [eboot]: the real presents go through `sceGnmSubmitAndFlipCommandBuffers` (thunk 0x3bf2290) from
   0x68ab20 (fn 0x68a9b0); its flipArg (9th argument, `push rbx`) is the 64-bit global 0x5605d90, read and then
   incremented. The only other readers (0xfadeac in 0xfadd30, 0xfb884c in 0xfb8800) do `mov rdi, [0x5605d90]; dec rdi;
   call 0xf88190` = `RHICompleteGraphEventOnFlip(GRHIPresentCounter - 1, ...)`. So the flip argument is
   `GRHIPresentCounter` at submit and a frame's fence index is its own flip argument. (The two direct
   `sceVideoOutSubmitFlip` calls, 0x689411 and 0x68a076, are blank flips, buffer index -1.)
3. **Dropped flips** [source]: the offset thread publishes PresentIndex + 1; the flip thread completes every fence
   with `PresentIndex <= SyncFrame`. A frame replaced before it is shown needs no report: the next shown frame's higher
   argument completes its fence.

As built (card ue4/flip-sync, 2026-12-03): the hook is at the wait's only call site, `RHIWaitForFlip` 0x69ea80's
`call 0x69eaa0` at 0x69ea90, and the wrapper calls the game's wait first and then rewrites its result (instead of
replacing the wait), so the event queue, the timeout and the shutdown user event keep working. The constants are in
read + execute text: the three readers' displacements move to two doubles in a host page instead of writing them.

## 5. Interactions

- Reflex: both set when the game frame starts. Mode 2 would replace Reflex's pacing, not stack on it; first tests with
  Reflex off (and on AMD / the Deck).
- `r.OneFrameThreadLag` 1 (default): the fence waited on is the previous frame's, so the game runs at most one frame
  ahead of the flip it keys on.
- DeltaTime bank: unaffected (it reads the same P); mode 2 makes the frame starts themselves follow the display.
- Display lock: on a fixed display its grid supplies both P and the vblank times.

## 6. Plan

1. Static: section 4 and the checks in 4a (done 2026-12-03).
2. Runtime: the `RHIWaitForFlip` hook (4a) and the constant readers moved (section 2), behind `GOW3_FLIP_SYNC` (fix
   built 2026-12-03, card ue4/flip-sync; not run).
3. Fixed 60 Hz, VSync on, display lock 1, Reflex off: `r.GTSyncType=2` first without the switch (the stock path on our
   reports), then with it.
   Measure: game submit to present (flip trace), frame starts, lows, pans (camera_cadence --pans).
4. The constant rewrite + slack, then 237 under G-Sync (Reflex off), then the Deck.

Each run needs the user's go; one change per launch.
