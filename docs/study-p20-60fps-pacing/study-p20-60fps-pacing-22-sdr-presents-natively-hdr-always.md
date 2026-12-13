Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 22

## 22. SDR presents natively, HDR always goes through NVIDIA's DXGI layer (2026-11-28 05:08-05:11)

Run: release `5e27541`, **237 cap (intended), HDR off** (`hdr_output=0`), NVIDIA "Prefer native" set (the user:
set for every run since section 20).
- PresentMon `research-data/pm/p20-cap200-sdr-20261128-051009.csv` (the tag says cap200; the cap was 237).
- WPR `research-data/wpr/p20-cap200-sdr-20261128-051041.etl`; export `research-data/p20/sdr237-150-152.csv`
  (game PID 20684).

PresentMon: Runtime **Other** (not DXGI), **Hardware: Legacy Flip**.

| on screen at 237 | avg | 1% low | 0.1% low | sd |
|---|---|---|---|---|
| HDR, DXGI layer (section 17) | 214.3 | 159.6 | 151.2 | 0.372 ms |
| **SDR, native** | **237.0** | **195.9** | **172.7** | **0.206 ms** |

- Presents sd 0.024 ms. msUntilRenderComplete 0.01 ms (HDR 237: 4.3).
- GPU per frame 4.20 ms (HDR: 4.67), so the cap holds.
- msUntilDisplayed 0.37-3.1 ms, lag-1 -0.44: some display-side jitter remains.

GPU contexts (SDR, native):
- the main context, submitted by 14932 (stage B) and 18324;
- one present context `...54757c90` with 2 render packets per frame (~0.67 ms submit -> done), submitted by 18324
  only;
- an MMIO flip (type 3) context, also from 18324.
- Game present events: Flip + MMIOFlipMultiPlaneOverlay.
- **No three lockstep contexts and no separate driver thread**: the present work is submitted on the presenting
  thread itself.

Sources (forum posts, not NVIDIA documentation):
- NVIDIA developer forum 312536 (user, 2024-11-07): Nsight shows the layered path doing "some copy" on a DX12
  context before presenting; "Prefer native" cut present time from ~0.4 to ~0.02 ms.
- 372433 (2026-06): NVIDIA staff on the two paths: "it reflects the capabilities of the underlying OS APIs".
- No source says when the driver picks the layered path, or that HDR forces it.

**Found (by observation, not documented):** with "Prefer native" set, every HDR10 run (A2B10G10R10 /
Hdr10St2084EXT swapchain) went through the DXGI layer and the SDR run did not.
- Likely reason (inferred): the native path flips through the kernel (MMIO flip) and has no way to signal the HDR
  colour space to Windows, which DXGI does (SetColorSpace1).

Next test: whether an scRGB swapchain (R16G16B16A16Sfloat / ExtendedSrgbLinearEXT, also offered) stays native.
- A diagnostic switch picking that format (colours wrong for the test, PresentMon's Runtime column is the answer).
- If it stays native, a real scRGB output (PQ -> linear, white at 80 nits) in the HDR pass.
