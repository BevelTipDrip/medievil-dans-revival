Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 23

## 23. R1 / R2 / R2b: no way to keep HDR native on this driver (2026-11-29)

Build `f9d8b62` (card present/hdr-present-path-tests), Prefer native set, 237 cap, PresentMon via
capture-session.ps1 (`research-data/pm/`).

| run | swapchain | where | present path (PresentMon) | on screen 1% low / 0.1% low / sd |
|---|---|---|---|---|
| R1 `p20-r1-exclusive-20261129-145144` | HDR10 + exclusive fullscreen `app` (acquire: Success) | level | **DXGI**, Independent Flip 0-46 s, Composed: Flip after an alt-tab | - |
| R2 `p20-r2-scrgb-20261129-152425` | scRGB R16G16B16A16 / extended sRGB linear | **main menu** (menu invisible in scRGB) | **DXGI**, Independent Flip | 200.4 / 167.7 / 0.100 ms |
| R2b `p20-r2-scrgb-20261129-152941` (tag reused; the log shows HDR10, no switch) | HDR10 | same main menu | DXGI, Independent Flip | 202.5 / 175.0 / 0.204 ms |

**Confirmed: with "Prefer native", every HDR swapchain (HDR10, HDR10 with exclusive fullscreen, scRGB) goes
through NVIDIA's DXGI layer; only SDR presents natively.**
- R1's swapchain recreated 12 times (3840x2160 / 0x0) after the alt-tab: exclusive loss -> recreation. Keep
  `GOW3_FULLSCREEN_EXCLUSIVE` off.
- The main menu does not show the in-level problem in either format (no 5.5 ms+ cluster), so whether scRGB makes the
  layer's work steadier in a level is open (R2 inconclusive on that).

Next: DXGI's cost.
- The layer's copy runs on its own GPU contexts: ~0.3 ms alone, 1.5-2.5 ms and uneven when the next game frame
  saturates the GPU (sections 19-21).
- Candidate lever: GPU scheduling priority. The driver offers VK_KHR_global_priority / VK_EXT_global_priority
  (+ query). Our graphics queue at LOW should let Windows' hardware scheduler run the layer's copy (normal priority)
  first.
- Other levers: a cap below the GPU-bound rate (works, section 21); an scRGB output in a level, if it proves steadier.
