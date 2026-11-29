# NVIDIA's DXGI-layered Vulkan present path: modes, cost, pacing tools, priority, settings (P20 research, 2026-11-29)

Research only: web + code reading + one `vulkaninfo` dump (no build, no game launch, no repo edits).

Tags used throughout:
- **[doc]**: NVIDIA / Microsoft / Khronos documentation or driver release notes.
- **[staff]**: a forum post by an NVIDIA employee (nv-lduc, "Lionel" = Lionel Duc, NVIDIA driver engineer, also the
  contact for VK_EXT_present_timing). It is not documentation, but it is the vendor's word.
- **[forum]**: a user report.
- **[measured]**: this machine (study-p20-60fps-pacing.md sections 16-24, or the `vulkaninfo` dump below).
- **[inf]**: my inference.

## 0. What this machine's driver exposes (measured, `vulkaninfo`, driver 616.92, 2026-11-29)

Full dump: `C:\Users\Ty\AppData\Local\Temp\claude\5c00bb375cea3270\78f7734e-4522-4580-95d1-94046d666589\scratchpad\p20\vulkaninfo-full.txt`.
- Implicit layer present: `VK_LAYER_NV_present (NVIDIA Presentation Layer)`.
- Device extensions relevant here: VK_KHR_present_id / present_wait, **VK_KHR_present_id2 / present_wait2**,
  **VK_KHR_swapchain_maintenance1** (+ EXT), **VK_KHR_present_mode_fifo_latest_ready**, **VK_EXT_present_timing**,
  VK_KHR/EXT_global_priority (+ global_priority_query), VK_EXT_hdr_metadata, VK_EXT_full_screen_exclusive,
  VK_NV_low_latency2, **VK_NV_present_metering** (provisional), VK_KHR_calibrated_timestamps.
- Features: presentId2, presentWait2, swapchainMaintenance1, presentModeFifoLatestReady, presentTiming,
  presentAtAbsoluteTime, presentAtRelativeTime, globalPriorityQuery: all true.
- Win32 surface (vulkaninfo's own 256x256 test window, so probably the native path, not the layered one):
  - present modes: FIFO, FIFO_RELAXED, MAILBOX, IMMEDIATE, FIFO_LATEST_READY;
  - minImageCount 2, maxImageCount 8 (so the port's `minImageCount + 1` = **3 images**);
  - FIFO is compatible with IMMEDIATE and MAILBOX (VkSurfacePresentModeCompatibilityKHR): with
    swapchain_maintenance1 the mode can be switched per present without recreating the swapchain;
  - VkPresentTimingSurfaceCapabilitiesEXT: presentTimingSupported = true, **presentAtAbsoluteTimeSupported = false,
    presentAtRelativeTimeSupported = true**, stage queries QUEUE_OPERATIONS_END and **IMAGE_FIRST_PIXEL_OUT**;
  - present scaling ONE_TO_ONE / ASPECT_RATIO_STRETCH / STRETCH supported;
  - formats include A2B10G10R10/HDR10_ST2084 and R16G16B16A16_SFLOAT/EXTENDED_SRGB_LINEAR.

Code state confirmed (read):
- `vk_swapchain.cpp:421` `image_count = capabilities.minImageCount + 1` (= 3).
- Usage ColorAttachment | TransferSrc | TransferDst (`:122`).
- Present mode from `FindPresentMode` (`:355-390`): FIFO with VSync on and `present_mode=auto`.
- Reflex: `ApplyLatencyMode` sets lowLatencyMode = true, boost = false, minimumIntervalUs = the cap.
  `LatencySleep` waits on a timeline semaphore (100 ms max) and then sets SIMULATION_START.
- `Present` sets SIMULATION_END, RENDERSUBMIT_START/END and PRESENT_START back-to-back before `presentKHR`, and
  PRESENT_END after it (`:271-283`).
- Acquire passes no fence (`:226`).
- No swapchain_maintenance1, present_id2 / present_wait2, present_timing or vkSetHdrMetadataEXT code.
- present_wait only with GOW3_DISPLAY_TRACE=1. Comment at `vk_instance.cpp:351`: "on NVIDIA (T-V120b) the wait
  returned at the present itself".
- `GOW3_QUEUE_PRIORITY` (`vk_instance.cpp:525-545`) chains VkDeviceQueueGlobalPriorityCreateInfo on the graphics
  queue only. The compute readback queue keeps the default. Supported levels are not queried
  (VkQueueFamilyGlobalPriorityProperties).

## 1. How the layer maps present modes and image counts onto DXGI

What is known:
- **The layered path is DXGI flip model.** [forum] Khronos thread 112055 (2025-08-24/26) has PresentMon showing
  Layered = "Hardware: Independent Flip" and Native = BitBlt / "Copy with GPU GDI" for a windowed app.
  [measured] Fullscreen native SDR here is "Legacy Flip" with MMIO flips; layered is DXGI, Independent Flip.
- **The layer copies on present.** [staff, nv-lduc 2026-03-13, forum 355848] "When doing this [auto present
  method], the driver may copy swapchain images to an internal buffer when the application calls
  vkQueuePresentKHR." Once the copy finishes the image can be reused, so vkAcquireNextImageKHR can return the same
  index repeatedly. "There is no implicit cycling order that the implementation has to follow."
- **FIFO does not block in vkQueuePresentKHR on the layered path, and NVIDIA says that is intended.**
  - [staff, nv-lduc 2026-06-05, forum 372433] Behaviour is "indeed intended". Native blocking "is not guaranteed,
    so cannot be relied upon". Use VK_KHR_present_wait (vkWaitForPresentKHR after the present).
  - [forum, same thread] Reporters say FIFO "runs effectively uncapped" through DXGI, that present_wait2 "doesn't
    cap the framerate to perfect 60 fps" (70-80 FPS), and that on multi-monitor present_wait2 returns before the
    vblank. 2026-11-27: "VK_KHR_present_wait doesn't change a thing ... the native however shows perfect pacing".
  - Earlier: [forum 251142, 2023-04-24 / 2025-04-21] on NVIDIA Windows present_wait "just returns immediately"
    with small swapchains while presentKHR blocks. That thread does not say which path.
- **MAILBOX on the layered path is vsync'd.**
  - [staff, 2026-03-13] It "is still V-Sync'ed but returns images earlier than the next vblank": "the behavior is a
    bit closer to VK_PRESENT_MODE_FIFO_LATEST_READY_KHR".
  - [forum, Khronos 112055] ~60 FPS in Layered vs ~4k FPS in Native.
- **IMMEDIATE is the VRR path NVIDIA names.** [staff, 2026-03-13] "On Windows, turning off V-Sync (i.e.
  VK_PRESENT_MODE_IMMEDIATE_KHR) should give you variable refresh rate."
  - [doc, Microsoft "Variable refresh rate displays", updated 2025-04-15] DXGI VRR / vsync-off requires flip model,
    DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING, and DXGI_PRESENT_ALLOW_TEARING, which "can only be used with sync interval
    0".
  - [inf] So the layer most likely maps IMMEDIATE to Present(0, ALLOW_TEARING) and FIFO to Present(1, 0).
  - [measured] G-Sync also engages with FIFO here (VSync-on G-Sync). Under the cap the two should look the same on
    screen. IMMEDIATE drops the "wait for the next vblank" part of each flip.
- **FIFO_RELAXED, FIFO_LATEST_READY, BufferCount, frame latency / waitable object: not documented.**
  - [doc, Microsoft SetMaximumFrameLatency] The DXGI default frame latency is 3 (1-16). An app cannot reach the
    layer's IDXGISwapChain, so its latency, BufferCount and waitable object are hidden. [inf] The layer's own queue
    is why FIFO "doesn't block".
- **Known pathologies on the layered path** (all [forum] unless marked):
  - Forum 355848 (2025-12 to 2026-11):
    - acquire returns the same index back to back;
    - "horrible frame pacing" with Vulkan + triple buffering + vsync + DXGI (RDR2, 591.74). Native or double
      buffering helps.
    - Darksiders Warmastered (610.62, 2026-06-29): **frame times alternating 4 / 28 ms with V-Sync, fixed by
      native**. No NVIDIA fix announced.
    - A user (2026-10-15 / 11-02) reports a fence passed to vkAcquireNextImageKHR and waited before the next
      acquire "VASTLY improved frametime consistency" (unverified).
  - Forum 312536 (2024-11-07, RTX 4090, 566.03): Nsight shows a DX12 context "used by nvogl64.dll" that "performs
    some copy and then presents". Prefer native cut present time "from almost 0.4ms to barely 0.02ms".
  - Forum 299584 (2024-07): input lag with FIFO; NVIDIA staff: large present queues, use present_wait or
    VK_NV_low_latency2 ("stronger guarantees").
  - NVIDIA fix [doc, Vulkan beta 582.35, 2026-02-17]: "Fix present-wait deadlock when switching present modes
    between FIFO and other present modes [Windows]". [doc, 582.30, 2026-01-23]: "Fixed hang on Windows with
    vkWaitForPresent2KHR and VK_KHR_swapchain_maintenance1".
  - [forum, Khronos 112055] Present scaling / gravity (VkSwapchainPresentScalingCreateInfoEXT) works only on
    native, not layered.

**Best combination for even pacing with G-Sync, and least overhead** [inf, from the above + P20 data]:
- The layer adds no pacing of its own worth relying on (FIFO non-blocking, present_wait early), so the pacing has to
  come from the app side. That is Reflex's minimumIntervalUs, which the port already uses.
- On this path the even-pacing lever is GPU contention, not the present mode (sections 19-24). The present mode is
  second order.
- FIFO + Reflex cap below refresh + G-Sync (the current setup) matches NVIDIA's guidance [doc, NVIDIA latency guide
  2020-10-01]: "V-SYNC ON with Reflex ... will automatically cap the framerate below the refresh rate".
- **IMMEDIATE + the same Reflex cap** is the NVIDIA-staff-named VRR mode. Worth one A/B (item C in section 6).
- **Avoid MAILBOX:** vsync'd here, behaves like latest-ready, so frames can be dropped/replaced.
- FIFO_LATEST_READY: unknown on this path, nothing found.
- Image count: no data for the layered path. 3 is the current value; 2 is a cheap A/B (item E).

## 2. The layer's GPU work per present, and what an app can do about it

Known:
- [staff] The copy into an internal buffer (above). [forum 312536] A copy on a DX12 context, then the present.
- [doc-ish] The NVCP tooltip, quoted in Khronos thread 112055 (2025-08-25): "The layered method can add minor
  memory and performance overhead."
- [measured] Per frame:
  - a driver thread (not ours) submits on three lockstep contexts: a wait for our frame, then two render packets
    (~0.3-0.5 ms and ~1.2 ms under contention);
  - a flip on a fourth context;
  - ~0.3 ms total with an idle GPU;
  - 1.5-2.5 ms when it overlaps our next frame;
  - ~0.36 ms GPU throughput cost in SDR (237 native vs 219.5 DXGI);
  - the same ~1.9 ms average in SDR and HDR10 (section 24).

What is not documented: whether there is format conversion or composition, why there are three contexts, and how
many DXGI back buffers the layer uses.

Inferences:
- **No format conversion should be needed for HDR10 or SDR.**
  - Vulkan A2B10G10R10_UNORM_PACK32 is bit-identical to DXGI_FORMAT_R10G10B10A2_UNORM, and B8G8R8A8 to
    DXGI_FORMAT_B8G8R8A8_UNORM. The colour space only needs SetColorSpace1.
  - SDR and HDR10 cost the same, so format is not what makes it expensive.
  - The packets are "render" type, so the copy is probably a shader/graphics blit.
  - A 4K 32-bit copy is ~66 MB of traffic, ~0.07 ms at the 4090's bandwidth. The ~0.3 ms solo cost is sync + blit
    + context switch overhead, not bandwidth.
- **scRGB (64-bit) doubles the bytes:** expect it to cost the same or more, never less. R2 (main menu) could not
  show a difference; not worth pursuing for cost.
- **The 1.5 / 2.5 ms bimodality looks like time slicing.** The layer's contexts and our C0 frame time-slice the
  graphics engine. Its ~0.3 ms of work completes after one or two slices of our frame. The two modes differ by
  ~1 ms, which would be one scheduler quantum. It explains why priority, not format, fixed it: with our queue LOW,
  the scheduler preempts our frame for the layer's work.
- **Things an app can try to reduce the work** (none documented to help):
  - Keep the extent exactly equal to the window/display (the port does: currentExtent), so the layer does not
    scale.
  - Exclusive fullscreen: measured useless for the path (R1 still DXGI), and fragile (12 recreations after
    alt-tab).
  - Fewer swapchain usage flags (drop TransferSrc/TransferDst if nothing uses them on swapchain images): unknown
    effect on whether the layer can read the image compressed. Speculative, low value.
  - VK_EXT_hdr_metadata (vkSetHdrMetadataEXT): exposed, not used by the port. It is a tone-mapping/correctness
    topic, not a cost or pacing lever.
  - swapchain_maintenance1 present scaling: reported not to work on layered (Khronos thread). Irrelevant at native
    extent.
- **The only way to remove the layer's copy for HDR is to not use the layer**: present through our own DXGI
  swapchain (D3D12 interop, item J). On this driver, HDR via the Vulkan WSI always goes through the layer
  (measured R1/R2/R2b). No source documents when the driver picks the layered path, or that HDR forces it.

## 3. Pacing tools on this path

| tool | status on the layered path | use |
|---|---|---|
| VK_KHR_present_wait | **unreliable**: [staff] recommended. [forum 372433, 251142] returns early / immediately. [measured T-V120b] returned at the present itself | measurement only, and not trustworthy here; do not pace on it |
| VK_KHR_present_wait2 / present_id2 | exposed (616.92). [forum 372433] "partially" works, returns before the vblank on multi-monitor. [doc 582.30] fixed a hang with maintenance1 | same as above; maybe better than wait v1, unproven |
| swapchain_maintenance1 present fence (VkSwapchainPresentFenceInfoKHR) | exposed. [doc spec] signals once the presentation engine "has taken a reference to the payloads" and "may not wait for the present operation to complete". [inf + staff] on the layer, likely when its copy is done (the image becomes reusable then) | a **CPU-side "layer copy finished" timestamp** for diagnosis; possible gate for the next frame (item H) |
| VK_EXT_present_timing | **exposed on Windows 616.92** (rel. time yes, abs. time no, stages QUEUE_OPERATIONS_END + IMAGE_FIRST_PIXEL_OUT; [measured] vulkaninfo on the native-path test window). [doc] NVIDIA release notes: added 581.89 (2025-11-14, "Prerelease"), fixes in 581.96 / 582.15 / 582.35 (mostly Linux). Khronos blog (2025-12-04, Lionel Duc): present_wait "lacks sufficient accuracy"; present_timing gives per-present feedback and target times | **best candidate for in-process display-time feedback** (replace the present_wait flip-trace column), then maybe relative-time scheduling. Unknown whether the layered path reports real DXGI timings: validate against PresentMon first (item F) |
| VK_NV_low_latency2 markers | [doc] vkLatencySleepNV is meant to run "before input sampling". The port sleeps right before present, with the five markers back-to-back (study section 6). The reflex-markers branch (R1, `b778c59`) moves submit markers to real points, but the sleep stays before the present | does not touch the layer's GPU contention. Only for the 60-cap adaptive sleep question. Low priority here |
| VK_NV_present_metering | [doc] provisional (2025-01-08), "evenly meter presents". Feature exposed | built for frame generation batches. Not for production; skip unless FG pacing on Vulkan needs it |
| frame queue depth | frames_queued=2 already rejected (card frames-queued-2). The layer's DXGI latency is hidden | nothing to gain |

None of these can make the layer's own GPU work shorter. Only scheduling (priority) or headroom (cap) can.
Present_timing could make the *measurement* honest under DXGI, and offers relative-time presents if Reflex's
interval proves too coarse [inf].

## 4. GPU scheduling priority

Documented:
- [doc, NVIDIA Vulkan release notes 456.62, 2020-09-29] "VK_EXT_global_priority support for Windows 10 with
  hardware scheduling enabled". [552.93, 2024-08-07] "Improve global queue HIGH and REALTIME priority behavior on
  Windows". So on NVIDIA Windows, global priority is a HAGS feature. **Keep HAGS on.** Without it the fix is
  expected to do nothing [inf].
- [doc, Khronos VkQueueGlobalPriority] "system-wide queue priority": LOW "is below the system default. Useful for
  non-interactive tasks", MEDIUM "is the system default priority". [doc, VK_KHR_global_priority] Above-default
  requests may fail with VK_ERROR_NOT_PERMITTED. The global level "shall take precedence over the per-process
  queue priority".
- [doc, Microsoft HAGS blog, Steve Pronovost, 2020-06-30] "Windows continues to control prioritization and decide
  which applications have priority among contexts". The GPU scheduler does "quanta management and context
  switching".
- [doc, D3D12 CommandQueue Dynamic Priority spec] D3D12 has a *process priority* (NORMAL / HIGH: "a non-yielding
  boost relative to other contexts within the same process") and a *global priority* (IDLE ... HARD_REALTIME,
  "relative to other apps in the system", some levels need elevation). Under HAGS, priority applies per scheduling
  group (NodeIndex + CreatorID).
- [doc, Microsoft GPU preemption] High-priority work such as DWM's can be delayed by non-preemptible long packets.

Not documented anywhere I found: an app using LOW on its own queue so that a driver present layer runs first. No
source either way. It is this project's own finding [measured: HDR10 237 1% low 160 -> 209, 0.1% 151 -> 189, sd
0.372 -> 0.098 ms].

Inferences:
- **The layer's contexts do not inherit our queue's priority.** We present from the LOW graphics queue, and the
  layer's work still went first. They sit at the default, and they are in our process (D3D12 inside our runtime,
  thread 22280).
- The app cannot set the layer's D3D12 queue priority: no API reaches it.
- D3DKMTSetProcessSchedulingPriorityClass [doc] moves the whole process, both us and the layer, relative to other
  processes. It cannot change the order inside the process.
- So **lowering our own queue is the only lever.**
- **MEDIUM = default = same as unset** (a control, no effect expected).
- **HIGH would make it worse**: our frame preempts the layer more. It may also need privilege.
- **A separate high-priority Vulkan present queue does not help.** The layer's work is not on the queue we present
  from. Our own final blit is already serialized behind the frame on C0.
- The proper "high-priority present queue" is our own D3D12 copy queue at D3D12_COMMAND_QUEUE_PRIORITY_HIGH
  (process-level boost): item J.
- **Risks of LOW:**
  1. Any other process's normal-priority GPU work now preempts the game instead of time-sharing: a browser or video
     on the second screen, Discord streaming, Wallpaper Engine, the NVIDIA overlay / recording (FvContainer),
     RTX Video. Expect worse lows with background GPU load. Test it.
  2. DWM already outranks games. When composed (alt-tab, overlays) it would preempt more readily; in Independent
     Flip DWM does little.
  3. In-process, the compute readback queue (default priority) now outranks graphics. Readbacks are small, but
     check stage-B stalls in the profile.
  4. Another vendor's mapping may differ: gate it to NVIDIA on Windows.
  5. The setting is fixed at device creation, but HDR can toggle at runtime. Decide it per run, not per swapchain.
  6. NVIDIA frame generation (DLSS FG) later runs its own queues and present metering. Re-test with FG.

## 5. Windows / NVIDIA settings for layered Vulkan presents

| setting | effect on this path | recommendation |
|---|---|---|
| NVCP "Vulkan/OpenGL present method" | Prefer native: SDR native (fast, Legacy Flip). HDR always layered on 616.92 [measured]. [forum] Native breaks some HDR/screenshot tools (libretro 2025-02-15) | Prefer native (SDR gains 0.36 ms). HDR is unaffected either way |
| HAGS | required for Vulkan global priority on NVIDIA [doc 456.62] | **on** |
| "Optimizations for windowed games" | [doc, Microsoft support] applies to DX10/DX11 blt-model games, moving them to flip | no effect expected: the layer is already flip model. Leave as is |
| MPO / Independent Flip vs Composed | Independent Flip = DWM out of the path. Composed: Flip (seen in R1 after alt-tab) adds composition and latency | treat PresentMon PresentMode != Independent Flip as an invalid run. Overlays (NVIDIA, RTSS, Game Bar, Discord) can demote it, and they caused the 60-cap jitter (section 16) |
| G-Sync "fullscreen" vs "fullscreen and windowed" | the layered swapchain is a borderless flip-model window. Whether "fullscreen only" G-Sync engages for an Independent Flip window was not established from sources | verify VRR with the monitor's refresh OSD / NVIDIA G-SYNC indicator for the current setting. Keep the one that works and do not change it mid-study |
| NVCP Low Latency Mode | [doc, NVIDIA gamescom 2019 driver post / latency guide 2020-10-01] DX9/DX11 only. "NVIDIA Reflex will override Ultra Low Latency functionality" | irrelevant (Vulkan + Reflex) |
| NVCP Max Frame Rate | a second limiter on top of Reflex's interval; not documented how they interact | off. One limiter (Reflex) |
| NVCP Vertical sync | [doc, latency guide] NVCP V-SYNC "will only work for Fullscreen applications". For windowed G-Sync + V-Sync + Reflex "use in-game VSYNC" | "Use the 3D application setting". The app's FIFO / IMMEDIATE choice then decides |
| Background GPU apps | matter more with LOW priority | close them for measurement runs, and test with one open for the risk check |

## 6. Ranked changes to try (frame-time consistency first)

Each item is one change, one launch, with the user's go. Measure with `capture-session.ps1` (F6 PresentMon 60 s).
Use the on-screen columns (msBetweenDisplayChange: 1% low, 0.1% low, sd, worst) and check PresentMode = Independent
Flip and Runtime. Use WPR JitterGpu + `slow_flips.py` for the layer's work per flip (mean / sd). Overlays off, same
spot. Current HDR10 237 baseline with LOW: 226.5 / 209 / 189 / sd 0.098.

**A. Make the LOW graphics-queue priority a real setting.** Default on for Windows + NVIDIA once B passes.
- Where: `vk_instance.cpp:525-545`. Read an ini key / launcher option instead of only GOW3_QUEUE_PRIORITY.
  Query VkQueueFamilyGlobalPriorityProperties (globalPriorityQuery = true here) and only request LOW if listed.
  Keep the readback queue at the default, or test it LOW too (one variable per run).
- Update the card present/hdr-present-path-tests.md, or a new card (patchmap).
- Expected: the HDR10 gain above, and the SDR-through-DXGI bursts gone.
- Risk: section 4 risks; it is a device-creation-time choice.

**B. Regression matrix for LOW before making it default.** One run each:
- SDR native 237: native also has a present context, ~0.67 ms. LOW may help or be neutral.
- HDR10 at 200 and 119 caps (should stay flat).
- HDR10 at the 60 cap (the P20 target).
- HDR10 237 with a background GPU load (a 4K video playing on the second monitor or in a window). This is the
  risk case.
- Unset vs `medium` once, to confirm medium = default.
- Pass rule: no worse 0.1% low than unset in any case. Judge by lows and worst frames.

**C. IMMEDIATE present mode with the Reflex cap (HDR10, LOW on).**
- Where: no code. `present_mode=immediate` in medievil.ini (launcher "Off, allow tearing"). Byte-safe CRLF edit,
  re-read the ini before launch.
- The cap 237 stays below refresh - 1, so the card's vsync rule does not drop it.
- Expected [inf]: the layer presents with SyncInterval 0 + tearing (NVIDIA staff: the VRR mode). That may remove a
  vblank wait in the DXGI queue, giving lower and steadier msUntilDisplayed and slightly better lows.
- Risk: tearing on any frame that exceeds the refresh, or below the VRR floor. Watch for it in panning.
- Measure: msUntilDisplayed distribution, lows, PresentMode column.

**D. Keep the cap below the GPU-bound rate, automatically.**
- Section 21 showed a 200 cap gives the layer idle time (1% low +21). With LOW this may be unnecessary. Re-run
  HDR10 at 237 vs 200 with LOW to see whether the headroom rule still buys anything.
- If it does: an "auto GPU-headroom" limit that sets Reflex minimumIntervalUs from measured GPU frame time +
  margin (`driver.cpp current_limit` / `SetLatencyInterval`). Larger change, after A/B.

**E. Swapchain image count 2 vs 3 under the layer.**
- Where: `vk_swapchain.cpp:421`, behind a new switch (e.g. GOW3_SWAPCHAIN_IMAGES).
- Expected: the layer releases images after its copy, so 2 may not stall. One frame less queued. [forum] Double
  buffering reduced RDR2's DXGI-path pacing problem.
- Risk: acquire blocking on the layer's copy (a CPU stall on the vblank thread), and on native SDR FIFO blocking
  more. Measure msInPresentAPI, acquire time in the flip trace, and lows. Low-medium priority.

**F. VK_EXT_present_timing as the display-time meter** (dev tools only, GOW3_DEV_TOOLS).
- Where: `vk_instance.cpp`: enable present_id2 + present_timing + calibrated_timestamps.
- `vk_swapchain.cpp Present`: chain VkPresentTimingsInfoEXT requesting IMAGE_FIRST_PIXEL_OUT, read back with
  vkGetPastPresentationTimingEXT on the display-wait thread, and write to the flip trace instead of present_wait.
- Expected: honest per-frame display times in-process under DXGI, if the layer forwards DXGI's timings. Validate
  against PresentMon's display times in one run.
- Later, if useful: presentAtRelativeTime (supported here) as a driver-side minimum interval.
- Risk: extension young on Windows (prerelease note 2025-11). The layered path may synthesize times.

**G. Acquire fence (cheap, forum-only evidence).**
- Pass a VkFence to vkAcquireNextImageKHR (`vk_swapchain.cpp:226`) and wait/reset it before the next acquire.
- [forum 355848] It reportedly "VASTLY improved frametime consistency" on the DXGI path.
- [inf] With Reflex pacing and inline presents the gain is doubtful. One A/B, measure lows.

**H. swapchain_maintenance1 present fence as a diagnostic, then a gate (fallback if LOW is rejected).**
- Add VkSwapchainPresentFenceInfoKHR per present and timestamp its signal in the flip trace. That gives "layer
  finished with the image" per frame.
- As a gate: hold the next frame's big submission until the previous present fence signals. That serializes the
  layer's ~0.3 ms instead of letting it stretch to 1.5-2.5 ms.
- Expected: even pacing at ~0.3 ms throughput cost (GPU idle during the copy).
- Risk: the fence may signal at "reference taken", not "copy done" (the spec allows that). Verify with WPR first.
  It adds a CPU wait on the submit path.

**I. Reflex markers at true points (reflex-markers branch R1).**
- Not expected to change the layer contention. It only matters for the 60-cap adaptive sleep (study section 6).
  Keep tabled for this question.

**J. Own DXGI swapchain via D3D12 interop (the "separate high-priority present queue" done properly).**
- What: a D3D12 device on the same adapter (LUID) with a flip-model swapchain and ALLOW_TEARING.
  SetColorSpace1(G2084) + SetHDRMetaData, the frame-latency waitable object (latency 1), and our own copy queue at
  D3D12_COMMAND_QUEUE_PRIORITY_HIGH. Vulkan renders into exportable images shared with D3D12
  (VK_KHR_external_memory_win32 + shared fences). The D3D12 queue copies into the back buffer and presents.
- Expected: full control of SyncInterval, latency, priority and colour space. The copy remains, but at a priority
  we choose and with no unknown layer queue. Also no dependence on NVCP settings.
- Risk / cost: large.
  - [forum, Khronos/Godot 5692] Vulkan cannot render into DXGI back buffers directly, so there is still one copy.
  - [doc-ish, Mesa MR 16200] Mesa's DXGI WSI is limited to 2 images.
  - Reflex (VK_NV_low_latency2 is tied to a VkSwapchain) would need the D3D12 Reflex path (NVAPI) instead.
  - Overlays, frame generation and RenderDoc interplay.
- Only if A-H leave the HDR path worse than SDR native.

Not recommended:
- MAILBOX: vsync'd, latest-ready-like on this path.
- HIGH / REALTIME priority: makes our frame preempt the layer.
- Exclusive fullscreen: still DXGI, fragile.
- scRGB for cost: more bytes, no evidence it helps.
- NVCP Low Latency Mode or Max Frame Rate.

## Sources

Documentation / release notes:
- NVIDIA Vulkan driver release notes: https://developer.nvidia.com/vulkan-driver (read 2026-11-29). Entries cited:
  - 456.62 (2020-09-29): global_priority with HAGS;
  - 552.93 (2024-08-07): HIGH / REALTIME on Windows;
  - 573.38 (2025-06-08): present_id2 / present_wait2;
  - 573.52 (2025-07-04): KHR swapchain_maintenance1, fifo_latest_ready;
  - 581.89 (2025-11-14): present_timing Prerelease;
  - 582.30 (2026-01-23), 582.35 (2026-02-17): present-wait fixes;
  - newest listed: 597.33 (2026-10-22).
- Khronos: VK_EXT_present_timing refpage (rev 3, 2024-10-09)
  https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_present_timing.html
- Khronos: VK_KHR_global_priority (rev 1, 2021-10-22)
  https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_global_priority.html
- Khronos: VkQueueGlobalPriority https://docs.vulkan.org/refpages/latest/refpages/source/VkQueueGlobalPriority.html
- Khronos: VkSwapchainPresentFenceInfoKHR
  https://docs.vulkan.org/refpages/latest/refpages/source/VkSwapchainPresentFenceInfoKHR.html
- Khronos: VK_NV_present_metering (provisional, 2025-01-08)
  https://docs.vulkan.org/refpages/latest/refpages/source/VK_NV_present_metering.html
- Khronos: VK_NV_low_latency2 https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VK_NV_low_latency2.html
- Khronos blog, Lionel Duc (NVIDIA), 2025-12-04
  https://www.khronos.org/blog/vk-ext-present-timing-the-journey-to-state-of-the-art-frame-pacing-in-vulkan
- Microsoft: Variable refresh rate displays (updated 2025-04-15)
  https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/variable-refresh-rate-displays
- Microsoft: IDXGIDevice1::SetMaximumFrameLatency
  https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgidevice1-setmaximumframelatency
- Microsoft DirectX blog: Hardware Accelerated GPU Scheduling (2020-06-30)
  https://devblogs.microsoft.com/directx/hardware-accelerated-gpu-scheduling/
- Microsoft: D3D12 CommandQueue Dynamic Priority spec
  https://microsoft.github.io/DirectX-Specs/d3d/D3D12_CommandQueue_Dynamic_Priority.html
- Microsoft: D3D12_COMMAND_QUEUE_PRIORITY
  https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ne-d3d12-d3d12_command_queue_priority
- Microsoft: D3DKMTSetProcessSchedulingPriorityClass
  https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/nf-d3dkmthk-d3dkmtsetprocessschedulingpriorityclass
- Microsoft: GPU preemption https://learn.microsoft.com/en-gb/windows-hardware/drivers/display/gpu-preemption
- Microsoft support: Optimizations for windowed games in Windows 11
  https://support.microsoft.com/en-us/topic/3f006843-2c7e-4ed0-9a5e-f9389e535952
- NVIDIA: System latency optimization guide (2020-10-01)
  https://www.nvidia.com/en-us/geforce/guides/system-latency-optimization-guide/
- NVIDIA: gamescom 2019 Game Ready driver (Low Latency Mode, DX9/DX11 only)
  https://www.nvidia.com/en-gb/geforce/news/gamescom-2019-game-ready-driver

NVIDIA staff on forums:
- "VSync behaviour with DXGI Swapchain" (2026-06-05 to 2026-11-27) https://forums.developer.nvidia.com/t/372433
- "Vulkan Swapchain FIFO stutter due to incorrect image rotation" (2025-12-28 to 2026-11-02; nv-lduc 2026-03-13)
  https://forums.developer.nvidia.com/t/vulkan-swapchain-fifo-stutter-due-to-incorrect-image-rotation/355848
- "Severe user input lag in Vulkan on Windows" (2024-07)
  https://forums.developer.nvidia.com/t/severe-user-input-lag-in-vulkan-on-windows/299584

User reports:
- "vkQueuePresentKHR switches to DX12 context and blocks GPU workload" (2024-11-07)
  https://forums.developer.nvidia.com/t/vkqueuepresentkhr-switches-to-dx12-context-and-blocks-gpu-workload/312536
- "presentKHR still blocks on windows even when using VK_KHR_present_wait" (2023-04-24 to 2025-04-21)
  https://forums.developer.nvidia.com/t/presentkhr-still-blocks-on-windows-even-when-using-vk-khr-present-wait/251142
- Khronos forum "Vulkan present mode: Preferred Native vs. Layered on DXGI Swapchain" (2025-08-24/26)
  https://community.khronos.org/t/vulkan-present-mode-preferred-native-vs-layered-on-dxgi-swapchain/112055
- "Use of DXGI Swapchain" (2025-04-02) https://forums.developer.nvidia.com/t/use-of-dxgi-swapchain-vulkan-opengl-present-method/329070
- libretro "Vulkan Visual Bug with Prefer Layered" (2025-02-15)
  https://forums.libretro.com/t/vulkan-visual-bug-with-prefer-layered/47240
- Guru3D 526.47 thread (2022, option's origin) https://www.guru3d.com/publish/comments/download-geforce-526-47-whql-drivers/
- Godot proposal 5692 (Vulkan via DXGI) https://github.com/godotengine/godot-proposals/issues/5692
- Mesa MR 16200 (DXGI WSI, 2 images) https://gitlab.freedesktop.org/mesa/mesa/-/merge_requests/16200
