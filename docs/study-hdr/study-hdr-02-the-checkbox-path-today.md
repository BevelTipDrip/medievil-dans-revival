Part of [study-hdr](../study-hdr.md) · section 02

## The checkbox path today [V]

- Launcher `'hdr': False` (`launcher/medievil_launcher.py:181`), stored in settings.json; on -> `env['GOW3_HDR']='1'`
  (`:577-578`); UI `:1648-1650`. No HDR key in run.py, medievil.ini, extra-env.txt, the in-game menu
  (`gow3_overlay.cpp`, `gow3_settings.*`), `ue4_pc_settings.py` or `graphics_options.py`.
- `IsHdrAllowed()` = `Flag("GOW3_HDR", false)` (`gpu/shim/core/emulator_settings.h:60`) -> instance extension
  (`vk_platform.cpp:200-202`).
- Swapchain: the only HDR pair is `A2B10G10R10UnormPack32` + `eHdr10St2084EXT` (`vk_swapchain.cpp:20-23`);
  `FindPresentFormat` (`:273-302`) sets `supports_hdr` once (pair offered and `GOW3_HDR`); `Create` uses
  `needs_hdr ? HDR : surface_format` (`:86`, `:460`).
- `Presenter::SetHDR` (`vk_presenter.h:74-84`) returns unless `swapchain.HasHDR()`; `Swapchain::SetHDR` acts only on a
  change: `waitIdle`, recreate, `ImGui::Core::OnSurfaceFormatChange` (an empty stub, `imgui_core.h:8`). Called on every
  flip with `req.port->is_hdr` (`videoout/driver.cpp:385-386`).
- `port->is_hdr` comes from `sceVideoOutConfigureOutputMode_` (`video_out.cpp:432-458`): colorimetry Any (0xFF) ->
  false; Bt2020PQ (12) -> true only with `GetPSFAttributes().support_hdr` (bit 29, `elf_info.h:55`, filled in
  `src/probe.c:1542-1550`, passed at `gow3gpu.cpp:95`); anything else INVALID_VALUE.
- `sceVideoOutGetDeviceCapabilityInfo` (`video_out.cpp:370-380`): 0x80 only with `IsHDRSupported()` and `support_hdr`.
- The game's video-out imports: Open / Close, flip and vblank events, `ConfigureOutputMode_`,
  `GetDeviceCapabilityInfo_`, flip / resolution / vblank status, `ModeSetAny_`, Register / Unregister buffers,
  `SetBufferAttribute`, `SetFlipRate`, `SetWindowModeMargins`, `SubmitFlip`, `WaitVblank`. No SetGamma / AdjustColor.
  SystemService imports have no HDR query. A second path (`0x68a0e0-0x68a178`) re-registers SDR buffers with mode Any.
- The HDR pixel format maps to `A2B10G10R10Unorm` (`image_info.cpp:31`), viewed as `A2R10G10B10Unorm`
  (`vk_presenter.cpp:353`): accepted. `post_process.frag` passes HDR through unchanged (no PQ / Rec.2020 handling).
- UE4 upscalers (TAA, FSR 3, FSR 4, DLSS): their "HDR" flag means linear scene colour before the tonemapper, not HDR
  output. Native AA and every preset at 1080p run on scene colour; scaled presets run on the tonemapped frame
  (`vk_temporal_upscaler.h:8-10`, `.cpp:413-416`), which would become PQ-coded; format checks expect
  `eB8G8R8A8Srgb` (`vk_temporal_upscaler.cpp:1915`, `vk_ue4_motion.cpp:605`).
