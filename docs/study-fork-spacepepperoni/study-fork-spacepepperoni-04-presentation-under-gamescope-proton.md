Part of [study-fork-spacepepperoni](../study-fork-spacepepperoni.md) · section 04

## 3. Presentation under gamescope / Proton

### 3.1 What the fork tells us

- **Their fork changes nothing in presentation** [code]. `vk_presenter.cpp` only gets the opt-in frame-wait serving,
  and `driver.cpp` only the movie limit step and statistics. `vk_swapchain.cpp` and `gpu/shim/window.cpp` are
  unchanged. They run natively through SDL3 on gamescope, never under Proton. So it holds no Proton fix.
- **Two hints, though:**
  - Their Deck mode deliberately avoids 1280x720 output (`2e0c6c2`). It uses the 1080p output with a 720p scene and
    lets gamescope scale.
  - Their AppImage needed the host's `libwayland` before any Vulkan driver loaded (`22d6f92`). That one is native
    only.

### 3.2 What run 1 shows (`data/deck-proton-1.log`, plan-linux-deck.md "Proton run 1")

- Black in **fullscreen and in borderless** (the user tried both), so the display mode is out.
- Audio plays, the two movies decode (149 / 159 frames), and the guest flips at a steady 60 FPS ("Perf" lines). Those
  lines count guest flips, not successful `vkQueuePresentKHR` calls.
- The run ends with "The game exited (code 1)" right after `Slow image create: 31.4 ms, 4096x4096` once the main menu
  loads.
- There is no `Fault:` line. Our Windows fault handler prints one and exits with 3 (`src/probe.c:192-252`). A guest
  `_exit` prints "guest requested _exit" (`runtime_kernel.c:179-183`), and a closed window exits with 0
  (`gpu/shim/gow3gpu.cpp:246-251`). **Code 1 with no message came from outside the runtime's own paths**: Wine, the
  Unix side of the driver, or an `exit(1)` in a library [inferred].
- **Since upstream 1.3.8, these presentation defaults changed (all on in run 1)**, from fix-inventory section 6 and
  `scripts/graphics_options.py:267-282`:
  - precise vblank tick (`GOW3_PRECISE_TICK`; spin via `CreateWaitableTimerExW(HIGH_RESOLUTION)`, which Wine may not
    honour, leaving a pure spin [inferred]);
  - presents on the vblank thread (`present_inline=1`, i.e. `GOW3_PRESENT_THREAD=0`);
  - precise limiter with hold;
  - time-critical + MMCSS priority (`GOW3_PRESENT_PRIORITY`).
- The Reflex path, present ids and present wait are inert on RADV without their variables (`vk_instance.cpp`
  CreateDevice: `GOW3_DISPLAY_TRACE`, `GOW3_REFLEX`).
- `window.cpp` gained only `FitWindowedSize` and the cursor hide.
- **The output size and its eboot patch are also new**: the run applied "Boot display size 1280x720" (log line 12),
  and our I1 boot-size patch was never run at 720p (plan-stage-b-split.md:1009).

### 3.3 Suspects for the black screen, ranked

1. **The 1280x720 output with our boot-size eboot patch.** The movies are black too, so whatever is wrong is wrong
   before any 3D scene. That points at the display path or the UI canvas size, not at scene features. Our 720p boot
   rect is the one untested part of that path. Upstream at 720p took a different route (live `r.SetRes`) and showed
   pictures, cropped. [inferred]
2. **Presentation threading and timing new since 1.3.8**: presenting from the vblank thread at time-critical
   priority, with the precise tick and limiter. Under winevulkan a present could fail every time (for example
   `OUT_OF_DATE` with no recreate if the window reports 0x0) while guest flips go on.
   `Presenter::Present` only recreates when the window size is non-zero (`vk_presenter.cpp`, the `swapchain.Present()`
   branch), and present results are not logged. [inferred]
3. **A `lab` GPU default that misbehaves on RADV under Wine**: the readback queue (D3, a second, compute-only queue
   family), new images undefined (N-11), park on unmap (N-24). Less likely: none of them is on the movie path's final
   copy to the swapchain [inferred].

### 3.4 Suspects for the exit after the menu loads, ranked

1. **GPU hang or device loss from lean barriers (b)**, sampled depth in `DepthReadOnlyStencilAttachmentOptimal`. The
   main menu is the first scene with shadow projections, and the fork's identical change "hung the render thread" on
   the Deck APU (`ec81d34`).
2. **Memory on the 1 GB UMA carve-out**: a 4096x4096 image was created just before. Our fixed buffers take
   device-local host-visible memory: ring 96 MiB and stream 128 MiB, plus residency chunks and the spare image block.
3. **The movie suspend hook at `OpenLevel`**, which fired at 16.4 s, right before the menu load (`GOW3_MOVIE_SUSPEND`,
   `src/probe.c:596-598`).

### 3.5 Tests: one change per launch, settings and variables first

Steam launch options take Linux environment variables in front of `%command%`, and Proton passes them to the game.
Before any launch:
- Read `journalctl -k -b` on the Deck over SSH for `amdgpu` ring timeouts or GPU resets from run 1 (if it has not
  rebooted since).
- Check `medievil-windows/user/crashdumps`.

| Launch | Where | Change (everything else as run 1) | Decides |
|---|---|---|---|
| P0 | **PC** | `output_resolution=1280x720` in the launcher, nothing else. No Deck needed | Black on the PC too means suspect 1 is confirmed, and the bug is ours at 720p, not Proton's |
| D1 | Deck | `PROTON_LOG=1 %command%` (already planned), run 1 settings | Wine's reason for exit code 1 (`steam-<appid>.log`: unhandled exception, Vulkan errors, RADV messages) |
| D2 | Deck | output **1920x1080**, `render_scale=67` (the fork's Deck mode) | Picture shown: suspect 1 (with P0) |
| D3 | Deck | if still black: `present_inline=0`, `present_precise_tick=0`, `present_limiter=standard` (upstream-like presentation, one preset change) | Picture shown: suspect 2; then bisect the three keys, one per launch |
| D4 | Deck | `GOW3_DEPTH_SAMPLE_IN_PLACE=0 %command%` | No exit at the menu: exit suspect 1 |
| D5 | Deck | `GOW3_MOVIE_SUSPEND=0 %command%` | Exit suspect 3 |
| D6 | Deck | `GOW3_CONSTANT_RING_MB=32 GOW3_STAGING_KEEP_MB=128 %command%` (one memory preset) | Exit suspect 2 |
| Code 1 | — | Log every `vkQueuePresentKHR` result that is not success, with the window and swapchain size (throttled), and print once whether the high-resolution waitable timer was created | Turns "black with flips" into a reason. Small, diagnostic only |
| Code 2 | — | Print `sampler2DViewOf3D` / `image2DViewOf3D` and the memory heaps at start (U1) | Facts for V3 and U1 on this driver |

D4 and D5 can be tried before D2 and D3 if the user wants the exit understood first. They do not depend on the
picture.
