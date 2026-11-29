---
id: hdr-present-path-tests
title: Diagnostics: exclusive fullscreen (GOW3_FULLSCREEN_EXCLUSIVE) and an scRGB HDR swapchain (GOW3_HDR_SWAPCHAIN=scrgb), to keep HDR off NVIDIA's DXGI layer (P20)
area: present
status: diagnostic
platforms: windows
default_windows: off
default_deck: off
origin: ours
class: G
commits:
files: gpu/shadps4/video_core/renderer_vulkan/vk_platform.cpp, gpu/shadps4/video_core/renderer_vulkan/vk_platform.h, gpu/shadps4/video_core/renderer_vulkan/vk_instance.cpp, gpu/shadps4/video_core/renderer_vulkan/vk_instance.h, gpu/shadps4/video_core/renderer_vulkan/vk_swapchain.cpp, gpu/shadps4/video_core/renderer_vulkan/vk_swapchain.h, gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp
symbols: global_priority, FullScreenExclusiveMode, FullScreenExclusiveNext, AcquireFullScreenExclusive, IsFullScreenExclusiveEnabled, ScrgbTest, HdrSurfaceFormat
switches: GOW3_FULLSCREEN_EXCLUSIVE, GOW3_HDR_SWAPCHAIN, GOW3_QUEUE_PRIORITY
tests: P20
docs: study-p20-60fps-pacing.md
depends_on:
related: hdr-output, reflex, inline-present
checked: 2026-11-28
---
## What it does

P20 section 22: with NVIDIA's "Vulkan/OpenGL present method" = Prefer native, SDR presents natively (PresentMon
Runtime "Other", Legacy Flip). Every HDR10 run went through the driver's DXGI layer instead: Runtime DXGI, and its
copy on three GPU contexts stretched to 1.5-2.5 ms at a saturated GPU. Two switches test what keeps HDR native:

- `GOW3_FULLSCREEN_EXCLUSIVE=allowed|app`: the instance enables VK_KHR_get_surface_capabilities2, the device
  VK_EXT_full_screen_exclusive ("Vulkan: VK_EXT_full_screen_exclusive enabled"), and every swapchain chains
  VkSurfaceFullScreenExclusiveInfoEXT (ALLOWED or APPLICATION_CONTROLLED) with the window's monitor. With `app` the
  swapchain acquires exclusive mode after each creation ("Swapchain: exclusive fullscreen acquire: <result>").
  A loss (VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT, e.g. alt-tab) recreates the swapchain and acquires again.
- `GOW3_HDR_SWAPCHAIN=scrgb`: HDR swapchains are R16G16B16A16Sfloat / ExtendedSrgbLinearEXT instead of
  A2B10G10R10 / Hdr10St2084EXT. HDR is still detected by the HDR10 pair. The HDR pass still writes PQ, so the
  picture is wrong (dim, flat): only for the present path. The overlay does not draw on it.
- Every swapchain creation prints "Swapchain: <format> <colour space>, WxH".
- `GOW3_QUEUE_PRIORITY=low|medium|high` (2026-11-29, section 24): the graphics queue is created with
  VkDeviceQueueGlobalPriorityCreateInfo (VK_KHR_global_priority, else the EXT), so Windows' GPU scheduler can run
  NVIDIA's DXGI layer copy (its own contexts, normal priority) before our next frame. Start-up line "Vulkan:
  graphics queue global priority <level>". The readback queue keeps the default.

## Invariants

- Both off by default; with neither set nothing changes (no extension, no pNext, the HDR10 format).
- The Win32 structs, the extension name macro and vkAcquireFullScreenExclusiveModeEXT exist only with
  VK_USE_PLATFORM_WIN32_KHR, which only vk_platform.cpp defines. The code there uses the raw C structs and the
  function by name (getProcAddr); other files use the plain C VkResult value cast to vk::Result.
- Acquiring fails while the window is not in front; presenting continues without exclusive mode until the next
  swapchain creation.

## Interactions

- hdr-output: the scRGB test bypasses its 10-bit swapchain; the frame image and HDR pass are unchanged.
- reflex: the full-screen-exclusive structs chain in front of VkSwapchainLatencyCreateInfoNV.
- NVIDIA's present method setting (driver, not ours): every P20 HDR run went through DXGI with Prefer native set.

## History and pitfalls

- Bash heredocs ate the `\n` in two printf strings (the frame-jitter-capture skill's pitfall): edit C++ with the
  Edit tool.

## Evidence

- R1 (HDR10 + exclusive `app`): acquire Success, still DXGI. R2 (scRGB, main menu): still DXGI. Section 23.
- GOW3_QUEUE_PRIORITY=low (2026-11-29, study section 25): HDR10 at 237 on-screen 1% low 160 -> 209, 0.1% low 151 ->
  189, sd 0.372 -> 0.098 ms; the DXGI layer's work per flip 1.97 -> 0.26 ms (WPR). Confirmed; same-day baseline
  pending.
