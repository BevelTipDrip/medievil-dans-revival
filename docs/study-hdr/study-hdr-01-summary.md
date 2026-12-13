Part of [study-hdr](../study-hdr.md) · section 01

## Summary

1. **The "Allow HDR output" checkbox does nothing for MediEvil today** [V]. The game's param.sfo declares no HDR
   (ATTRIBUTE `0x800020` in 01.00 and 01.02, bit 29 clear), and the port reports an HDR display (BT2020_PQ) only with
   `GOW3_HDR` **and** an HDR10 surface **and** that bit. The game always sees an SDR display. The checkbox's only
   effect is the instance extension `VK_EXT_swapchain_colorspace`.
2. **The game does contain UE4's PS4 HDR10 output path** [V]. At RHI init it reads the display's HDR capability
   (`sceVideoOutGetDeviceCapabilityInfo_(h, &cap, 8)`, `cap & 0x80` -> `GRHISupportsHDROutput`, byte `0x5b2f558`, code
   `0x688790`). The backbuffer setup `0x6893c0` (from `RHICreateViewport` `0x69e990` / `RHIResizeViewport` `0x69ea20`)
   uses `IsHDRAllowed() && IsHDREnabled() && GRHISupportsHDROutput`: then display buffers in `0x88740000`
   (A2R10G10B10 BT2020 PQ) instead of `0x80000000` (A8R8G8B8 sRGB), and `sceVideoOutConfigureOutputMode_` with
   colorimetry 12 (Bt2020PQ). `IsHDRAllowed` (`0xfa9af0`): command line `-hdr` / `-nohdr`, else `r.AllowHDR`;
   `IsHDREnabled` (`0xfa9a20`): `r.HDR.EnableHDROutput`. Both default 0 and **none of the game's 29 config inis sets
   any HDR, tonemapper, gamma or color cvar** [V]. PreInit forces both to 0 at SetByCode when the capability is missing
   (`0x874c-0x894c`) [V].
3. **The game has HDR plumbing but no HDR menu**, and a Brightness slider [V]. `OverbiteGameInstanceFunctions.
   ApplyOptions` calls `EnableHDRDisplayOutput(SupportsHDRDisplayOutput() AND SaveData.HDR, 1000)`; `SaveData.HDR`
   defaults false; `PMENU_HDR` exists only in `Game.locres`, no widget uses it. Brightness
   (`UI/OptionsMenu/WidgetBrightnessSettings`) runs `gamma <FClamp(B*4.5+0.5, 0.5, 5.0)>` (UE4's `gamma` command,
   `GEngine->DisplayGamma`, default 2.2 at the save default B = 0.3778).
4. **The port's HDR present path is unfinished** [V code]: the intermediate frame image and the post-process pipeline
   stay in the SDR surface format (`RecreateFrame` uses `swapchain.GetSurfaceFormat()`, `vk_presenter.cpp:234`,
   pipeline `:165`; the HDR switch `:1203-1206` recreates the frame in the same format), so PQ values would be cut to
   8 bits and then blitted into the 10-bit swapchain (banding [I]); the overlay pipeline is built for the SDR format
   but draws into the swapchain image (`vk_presenter.cpp:166`, `:975`, `gow3_overlay.cpp:2794-2811`): a format
   mismatch, and sRGB UI values read as PQ; FSR1's HDR mode squares the colour (`fsr.comp:67-75`), wrong for PQ;
   no paper-white / peak-nits handling, no scRGB; screenshots would save raw PQ. (One agent read the presenter as
   "already matching"; the other found these specifics. Treat it as needing work.)
5. **UE 4.21's HDR controls in this build are few** [V]: on/off, output device (1000 or 2000-nit ACES ST-2084, or
   scRGB which the PS4 RHI cannot make), gamut, UI level / composite mode. No `r.HDR.Aces.*`, no peak / mid luminance
   cvar, no `r.DisplayGamma`, no PS4 HDR cvar. A real paper-white or peak-nits slider has to be done by the port.
