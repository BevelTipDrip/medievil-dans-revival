Part of [study-hdr](../study-hdr.md) · section 07

## RenoDX's Unreal Engine approach (research agent, 2026-11-17; MIT licence)

Read from source: clshortfuse/renodx `bfdb52d` (`src/games/unrealengine`, `src/shaders/{draw,tonemap,colorcorrect}.hlsl`,
`tonemap/reno_drt.hlsl`, `games/halocampaignevolved`, `games/robocop`) and marat569/renodx `11089c9`
(`src/games/ue-extended`). [V] read in source, [I] inference.

- **What it replaces [V]:** only UE's LUT builder (CombineLUTs; ~217 hash-specific copies) plus one swap-chain pass;
  the generic mod leaves the tonemapper and the UI composite alone (per-game mods replace the composite). The 32^3
  R10G10B10A2 LUT is upgraded to RGBA16F.
- **Keeping the SDR look [V]:** inside the builder it captures the untonemapped colour U (after white balance and
  ColorCorrectAll, before blue correction and the film curve), lets the whole SDR chain run to the graded SDR colour G,
  then skips UE's output-device switch (no ACES ODT) and outputs an upgrade: N = neutral SDR tonemap of U (100-nit
  peak, 0.18 -> 0.18); ratio = Y(U)/Y(N) below the curve, else (Y(G) + Y(U) - Y(N)) / Y(G); faded in by
  saturate(Y(U)); out = hue-corrected (OKLab) G * ratio. So the SDR grade holds up to SDR white and only the luminance
  the SDR curve removed comes back above it. Newer UE mods instead extend UE's own film curve linearly above 0.18.
- **Then [V]:** a luminance-based Reinhard roll-off (RenoDRT: mid-grey kept, peak reached at a white clip of 65,
  OKLab hue correction, gamut clamp), gamma 2.2 emulation (`decode2.2(encode_sRGB(c))`, the default "Gamma correction
  2.2"), x game nits, PQ BT.2020, / 1.05 for UE's LUT scaling. No BT.2390 EETF in the UE paths.
- **Defaults [V]:** peak 1000 (replaced by the detected display peak), game brightness 203, UI brightness 203, gamma
  correction 2.2, hue processor OKLab, scene grading strength 100. UE mods override FilmBlackClip to 0 ("prevents
  crushing or black raise").
- **UI and video [V]:** the UI is decoded sRGB (or 2.2 with UI gamma correction), the scene PQ normalised by UI nits,
  both re-encoded 2.2 and blended premultiplied (ui + scene * (1 - a)), then x UI nits, clamp to peak, PQ. Videos drawn
  as UI land at UI nits with 2.2 decoding; startup videos as sRGB at paper white, no expansion.
- **For MediEvil [I]:** the raised blacks / low contrast (H3, H14) match the ACES ODT path plus sRGB-vs-2.2; the washed
  out UI and movies (the user, 2026-11-17) match an sRGB UI decode where the SDR display used 2.2. Both point at our own
  versions of the combine LUT builder (`a4152b3be93c832a`) and the UI composite (`c401ca35f9bceb8e`).
