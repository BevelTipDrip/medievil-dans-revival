Part of [study-hdr](../study-hdr.md) · section 03

## Engine variables (both builds register the same set) [V]

Flags: `0x20` RenderThreadSafe, `0x40` Scalability, `0x04` ReadOnly. Object addresses: 01.02 / 01.00 (TAutoConsoleVariable,
`IConsoleVariable*` at +8 as in the port's `ue4_cvars[]`; the scan matches the existing `r.BloomQuality` row). "Live" [I].

| Cvar | Type, default, flags | What it does | Object | Live |
|---|---|---|---|---|
| r.AllowHDR | int 0, 0x04 | HDR-compatible swapchain if platform and display support it; `-hdr` / `-nohdr` override | 0x5ba21c0 / 0x5ba2180 | at viewport create / resize |
| r.HDR.EnableHDROutput | int 0, 0x20 | hardware HDR output | 0x5ba2208 / 0x5ba21c8 | sink next frame; buffers on resize |
| r.HDR.Display.OutputDevice | int 0, 0x60 | 0 sRGB, 1 Rec709, 2 gamma (r.TonemapperGamma), 3 / 4 ACES 1000 / 2000-nit ST-2084, 5 / 6 scRGB, 7 linear EXR | 0x5ba21f0 / 0x5ba21b0 | yes |
| r.HDR.Display.ColorGamut | int 0, 0x60 | 0 Rec709, 1 DCI-P3, 2 Rec2020, 3 ACES, 4 ACEScg | 0x5ba21d8 / 0x5ba2198 | yes |
| r.HDR.UI.Level | float 1.0, 0x20 | UI luminance when composited into HDR | 0x5be8c68 / 0x5be8c28 | yes |
| r.HDR.UI.CompositeMode | int 1, 0x20 | 0 standard, 1 shader pass for HDR blending | 0x5be8c80 / 0x5be8c40 | probably |
| r.TonemapperGamma | float 0, 0x60 | fixed gamma with OutputDevice 2 | 0x5ba2220 / 0x5ba21e0 | yes |
| r.Gamma | float 1.0, 0x20 | "gamma on output" (use not checked) | 0x5ba2238 / 0x5ba21f8 | ? |
| r.TonemapperFilm | int 1, 0x20 | film tonemapper | 0x5b92730 / 0x5b926f0 | yes |
| r.Tonemapper.Quality | int 5, 0x60 | 0 basic .. 5 + grain jitter (vignette 2, grain 4) | 0x5c1a0b8 / 0x5c1a078 | yes |
| r.Tonemapper.Sharpen | float 0, 0x60 | tonemapper sharpening (overlaps RCAS: leave out) | 0x5ba21a8 / 0x5ba2168 | yes |
| r.Tonemapper.GrainQuantization | int 1, 0x60 | anti-banding noise | 0x581a410 / 0x581a3f0 | yes |
| r.Tonemapper.MergeWithUpscale.Mode / .Threshold | int 0 / 0.49, 0x60 | leave alone (upscaler hooks) | 0x5b96550 / 0x5b96568 | yes |
| r.Color.Min / Mid / Max | float 0 / 0.5 / 1.0, 0x20 | black lift, mid-tones, highlights | 0x5b926d8 / 0x5b926f0 / 0x5b92708 (01.00 -0x40) | yes |
| r.EyeAdaptationQuality | int 2, 0x60 | eye adaptation | 0x581a3c8 / 0x581a3a8 | yes |
| r.EyeAdaptation.PreExposureOverride / .MethodOveride / .Focus | float 0 / int -1 / float 1 | overrides | 0x5b95040 / 0x5b95058 / 0x5b95070 | yes |
| r.SceneColorFormat / r.PostProcessingColorFormat | int 4 / 0, 0x60 | FloatRGBA scene colour | 0x581a008 / 0x581a038 | better at startup |

Project values: `r.DefaultFeature.AutoExposure=False`, `r.DefaultFeature.Bloom=True` (`OVERBITE/Config/DefaultEngine.ini`);
BaseScalability @3: `r.Tonemapper.Quality=5`, `r.Tonemapper.GrainQuantization=1`, `r.EyeAdaptationQuality=2`,
`r.BloomQuality=5`, `r.SceneColorFormat=4`; PS4 device profiles: nothing HDR. Not cvars: `GEngine->DisplayGamma` (the
`gamma` command only; the port has no console-command path), `UGameUserSettings` HDR nits (the game passes 1000).

What the engine does [V]: the sink `0x274b7b0` (on a change of `GRHIIsHDREnabled`, `0x5b2f557`) sets OutputDevice =
HDR ? (nits <= 1000 ? 3 : 4) : 0 and ColorGamut = HDR ? 2 : 0 at SetByDeviceProfile (`0x05`). `EnableHDRDisplayOutput`
(`0x20bca70`) rounds nits to 1000 / 2000 and sets `r.HDR.EnableHDROutput` at SetByGameSetting (`0x02`).
