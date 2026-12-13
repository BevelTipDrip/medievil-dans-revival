Part of [study-hdr](../study-hdr.md) · section 05

## Two routes

- **A, the game's own HDR10** (real HDR highlights from the scene's linear colour through ACES):
  1. `video_out.cpp:375` / `:449`: report BT2020_PQ and accept Bt2020PQ when `GOW3_HDR` is on and the surface offers
     HDR10, ignoring the param.sfo bit (or set bit 29 in probe.c when HDR is asked for).
  2. Pak: `r.AllowHDR=1`, `r.HDR.EnableHDROutput=1` (startup); runtime rows for OutputDevice 3 / 4 and UI level.
  3. Presenter: frame image and post-process pipeline in a 10-bit format with HDR; the overlay pipeline for the HDR
     format with PQ encoding of the UI and a UI brightness; FSR1 / RCAS on PQ data (disable or convert); screenshots
     converted to SDR; check the scaled upscaler presets, FSR 3 frame generation and the frame map's `Tonemap` hash on
     PQ data (DLSS / FSR on scene colour are unaffected).
  4. Port-side paper-white / peak-nits: decode PQ, scale, re-encode in `post_process.frag` (live).
- **B, port-side SDR -> HDR** (inverse tonemap of the SDR frame to PQ / scRGB with paper-white): simpler, the overlay
  stays consistent, but highlights are only expanded. Windows Auto HDR / RTX HDR on the Vulkan swapchain: no code [I].
