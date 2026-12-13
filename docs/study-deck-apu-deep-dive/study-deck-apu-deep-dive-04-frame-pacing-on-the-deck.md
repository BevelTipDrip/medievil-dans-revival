Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 04

## 3. Frame pacing on the Deck

### 3.1 How gamescope presents a native Vulkan game (WSI layer source, `ValveSoftware/gamescope` master, commits to 2026-10-16) [web/code read]

- The layer (`VkLayer_FROG_gamescope_wsi`) wraps the game's surface. If the window can bypass Xwayland, the
  swapchain goes to gamescope directly over its `gamescope_swapchain` protocol. Otherwise it falls back to the X11
  surface.
- **The driver always gets `VK_PRESENT_MODE_MAILBOX_KHR`.** The code says: "Always send MAILBOX as the mode to the
  driver, as we implement FIFO ourselves -- using the Gamescope swapchain protocol." The app's chosen mode is passed
  to gamescope with `gamescope_swapchain_set_present_mode`. So FIFO, MAILBOX and IMMEDIATE are compositor policies on
  the Deck:
  - FIFO: gamescope shows each frame in order, at vblank;
  - MAILBOX: the newest frame at each vblank;
  - IMMEDIATE: tearing flips, only with "Allow tearing".
- **minImageCount is forced to 3** unless `GAMESCOPE_WSI_MIN_IMAGE_COUNT` / `vk_wsi_override_min_image_count` say
  otherwise.
- At instance creation it sets `vk_xwayland_wait_ready=false` and `vk_khr_present_wait=true`. Present wait is on for
  every game under gamescope. The platform study's G1 item (`vk_xwayland_wait_ready`) is therefore already handled
  wherever the layer loads.
- **`VK_EXT_present_timing`** is implemented by the layer since September-October 2026 (commits "implement
  VK_EXT_present_timing support", "keep monotonic time 64-bit"). It is fed by gamescope's `past_present_timing`
  events and `refresh_cycle`, with `PRESENT_AT_NEAREST_REFRESH_CYCLE`. `VK_GOOGLE_display_timing` data comes from the
  same source.
- **Steam's limiter:** gamescope announces its limiter state with the `gamescope_limiter` protocol.
  - When it is "forcing FIFO" and the client is *frame-limiter aware*, the layer offers only FIFO. Aware clients are
    DXVK ≥ 2.3, vkd3d ≥ 2.12, or anything with `GAMESCOPE_WSI_FRAME_LIMITER_AWARE=1`.
  - Our port is not aware by default, so Steam's limiter works on it through gamescope's older mechanism [inferred].
- Whether SteamOS 3.9.5's gamescope already has the present-timing commits is unknown: read
  `vulkaninfo | grep -i present_timing` inside Game Mode, or the layer's `[Gamescope WSI] Created swapchain ...
  presentTiming:` line in our log.

### 3.2 What the port does today [code]

- Present mode (`vk_swapchain.cpp:307-337`):
  - VSync on → FIFO;
  - VSync off → MAILBOX, else IMMEDIATE;
  - a named mode can override both.
- Present wait and present ID are enabled only with `GOW3_DISPLAY_TRACE=1` (`vk_instance.cpp:344-351`). They were
  turned off because on NVIDIA the wait returned at the present itself. **That reason does not hold under gamescope**
  (3.1).
- Reflex (`VK_NV_low_latency2`) is NVIDIA only. On AMD the Precise limiter is used.
- The vblank tick runs on `steady_clock` with no display feedback. On the PC it drifted ~25 ppm against the display
  (study-vrr-present-pacing).
- `Common::SetCurrentThreadRealtime` is a no-op on Linux (`common/thread.cpp:76-78`). `BoostPresentingThread` is
  Windows only (`driver.cpp:104+`). So the vblank and present threads run at normal priority on the Deck.
- `PreciseWait` on Linux is `sleep_until(slot - spin)` plus a `_mm_pause` spin (`driver.cpp`, 700 us by default with
  the precise tick). Linux's default timer slack is 50 us, so a 100 us spin would do. The Deck preset already runs
  with the precise tick off.

### 3.3 AMD Anti-Lag on Linux [web]

- Mesa 25.3 (2025) shipped `VK_AMD_anti_lag` as an implicit layer shared by Mesa's drivers.
- Valve's Daniel Schürmann replaced it with a RADV-native implementation on the common `vk_frame_pacer`, merged
  2026-10-08 for **Mesa 26.3**. The delay is computed as `avg_frame_time + queuing_delay - min(deviation, 1 ms)`,
  with the queuing delay measured from calibrated timestamps at submit and at GPU start. No latency numbers have been
  published.
- The Deck runs RADV 26.1.99 [log], so it has the layer, if Steam's runtime loads it. `vulkaninfo | grep anti_lag`
  settles that.
- For the port: `vkAntiLagUpdateAMD` (mode on, `maxFPS` = cap, the input stage) goes where the Reflex sleep goes, on
  the thread that fires the vblank event the game's frame waits for. It cuts the GPU queue (the ~15.6 ms
  `queued → gpu_ready` of run 4) and so the latency. It does not make stage B faster [inferred].

### 3.4 What the pacer should do differently on the Deck [inferred, from 3.1-3.3 and the logs]

1. **Panel refresh = cap = tick.**
   - The OLED panel accepts integer refresh rates from 45 to 90 Hz. The unified frame-limit slider sets both, or they
     can be set separately in developer settings [web, community].
   - The port's PC rule ("a cap holds when the tick is the cap") then holds without beating against a 90 Hz grid. That
     beating is the likely source of the user's 10 / 20 ms ping-pong at ~62 FPS on 90 Hz: MAILBOX picks the newest
     frame at 11.1 ms vblanks.
   - Use VSync on (FIFO, so gamescope's FIFO) with the tick at the refresh. Precise tick off: Proton run 4 was flat at
     60 [log].
   - The Deck preset picks the refresh from the content: 60 today, higher once stage B allows.
2. **Lock the tick to gamescope's vblank instead of `steady_clock`.**
   - With present timing (or present wait plus `refresh_cycle`), the vblank thread learns the real refresh period and
     phase. It then corrects its period (drift) and fires the guest's vblank a fixed margin before gamescope's latch.
   - On the PC this was impossible on NVIDIA; on the Deck the data is real.
   - Effort M: a feedback loop in `PresentThread`, behind a switch.
3. **Present wait instead of a fixed spin.** With FIFO under gamescope, `vkWaitForPresentKHR(id - 1)` on the present
   thread is a true back-pressure point. It can replace the tick's spin and the `GetRenderFrame` pool wait as the
   pacing source when the cap equals the refresh.
4. **Anti-Lag as the AMD limiter mode,** after 1-3: one switch, latency only. Measure with the flip trace's
   submit-to-presented time.
5. **Thread priority for the vblank and present threads on Linux** (section 4.1: rtkit, or EEVDF slices). Today they
   compete at nice 0 with ~77 threads on 8 CPUs, so a late tick shows as a long frame.
6. **Steam's limiter, tested once with `GAMESCOPE_WSI_FRAME_LIMITER_AWARE=1`.** `run.py` would need a
   `GAMESCOPE_` prefix, or a launch option.
   - Then gamescope's limiter forces our swapchain to FIFO and paces it, with no port tick.
   - It is the closest the Deck has to a driver-paced cap, as Reflex is on the PC. Compare the lows with the port's
     limiter at the same cap.
7. **Not on the Deck:** VRR modes and the 960 / 480 Hz ticks. The internal panel is fixed-refresh, and the spin costs
   power.
