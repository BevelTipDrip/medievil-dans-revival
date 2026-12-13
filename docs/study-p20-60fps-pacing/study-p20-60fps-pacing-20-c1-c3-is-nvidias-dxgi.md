Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 20

## 20. C1-C3 is NVIDIA's DXGI present layer; "Prefer native" did not apply (2026-11-28 04:12-04:15)

Run: release build, 237 cap, overlays off, NVIDIA Control Panel "Vulkan/OpenGL present method" = Prefer native (as
set by the user). It was the first run of `research/tools/capture-session.ps1` (F6 PresentMon, F8 WPR `-Gpu`; after
the `cdda6e6` fix).
- PresentMon: `research-data/pm/p20-native237-20261128-041408.csv`.
- WPR: `research-data/wpr/p20-native237-20261128-041423.etl`; export `research-data/p20/native237-100-102.csv`.

- PresentMon: unchanged against the DXGI run. On screen: average 214.8, 1% low 153.9, sd 0.419 ms (section 17:
  214.3 / 159.6 / 0.372). Runtime still **DXGI**, Hardware: Independent Flip.
- GPU contexts: the same structure, C1-C3 included.
- **Submitting threads** (QueuePacket/Start ThreadID, sampled stacks via `etw_thread_profile.py`):
  - 24944 = stage B (`DrawPipe::Run`): the game frame on C0.
  - 25144 = our vblank thread (`VideoOutDriver::PresentThread` -> `Presenter::Present`, Reflex): our blit on C0 (the
    same queue as the game, tiny packets).
  - **22280 = no runtime code at all, only system / driver samples. It makes the DXGI Present call and submits all
    of C1-C3 and the flip.**

**Found: C1-C3 (the 1.5-2.5 ms of GPU work per frame whose variation makes the 237 jitter, section 19) is NVIDIA's
Vulkan-on-DXGI present layer (`VK_LAYER_NV_present`) on its own thread and contexts, not port code.** Alone (119
cap) the work after the present takes ~0.3 ms. At a saturated GPU it shares the GPU with the next game frame and
stretches to 1.5-2.5 ms, unevenly.

"Prefer native" did not take effect in this launch (DXGI runtime, the layer's thread present).

Options:
1. Native present done right: the setting on the profile of the exe that runs (`out\medievil-runtime.exe`, or
   global), the game started after the change. Watch for DWM composition / VRR in native mode
   (`display_mode=fullscreen`).
2. GPU headroom: a cap just below the GPU-bound rate (~200 here) should give the layer idle time, as at 119 (flat).
3. Port-side (later): gate the next frame's GPU start behind the layer's work (a present fence from
   VK_EXT_swapchain_maintenance1, if NVIDIA's layer signals it after its copy).
