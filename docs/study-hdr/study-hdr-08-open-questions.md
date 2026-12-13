Part of [study-hdr](../study-hdr.md) · section 08

## Open questions (each needs a run with the user's go)

1. With `GOW3_HDR=1`, Windows HDR on and the 4090: is the HDR10 surface pair offered? (needs a log line)
2. Which buffer format / colorimetry the game uses at boot (the RegisterBuffers `LOG_INFO` is filtered: needs a line).
3. With the capability forced and the pak cvars: does the game switch to `0x88740000` / colorimetry 12, are the cvars
   in time for RHI init, and how do the overlay and the upscaler presets look?
4. Does the game's options menu show anything HDR once the capability is reported (`PMENU_HDR` has no widget)?
5. Does an r.SetRes resize switch HDR on / off live? (`0x6893c0` waits for flips and re-registers buffers)
6. Is `r.Gamma` read anywhere? Does OutputDevice 3 / 4 change the Tonemap shader hash the frame map keys on?
7. Art: the game shipped SDR-only; how its ACES PQ output looks is the user's call.
8. Blue blotches (queue row): not HDR output (the game never enters it); likely an inf / NaN or out-of-range value in
   the linear scene colour at 1080p (reconstruction runs there), same family as the RenderDoc warm-cache row [I].
