---
id: queue-priority
title: The graphics queue below the default GPU priority on Windows + NVIDIA, so NVIDIA's DXGI present layer runs first (present_low_priority, GOW3_QUEUE_PRIORITY)
area: present
status: active
platforms: windows
default_windows: on
default_deck: off
origin: ours
class: G
commits:
files: gpu/shadps4/video_core/renderer_vulkan/vk_instance.cpp, scripts/graphics_options.py, launcher/medievil_launcher.py, tests/test_graphics_options.py
symbols: global_priority, use_global_priority, PRESENT_FLAGS, present_environment
switches: GOW3_QUEUE_PRIORITY, present_low_priority
tests: P20
docs: study-p20-60fps-pacing.md, research-dxgi-layer-2026-11-29.md
depends_on:
related: hdr-present-path-tests, reflex, inline-present, hdr-output
checked: 2026-11-29
---
## What it does

NVIDIA presents Vulkan through its DXGI layer for every HDR swapchain, and in SDR unless the NVIDIA Control Panel's
"Vulkan/OpenGL present method" is Prefer native. The layer copies each frame on its own GPU contexts at the system
default priority. Beside our next frame at the same (default) priority, that copy stretched unevenly at a
saturated GPU (1.5 / 2.5 ms instead of ~0.3), and the flips with it.

`GOW3_QUEUE_PRIORITY=low|medium|high` creates our graphics queue with `VkDeviceQueueGlobalPriorityCreateInfo`
(VK_KHR_global_priority, else the EXT). Medium is the system default, so `medium` equals unset. At low, Windows'
hardware scheduler runs the layer's copy as soon as our frame is done.
- The launcher's Frame rate section has "Steadier frames through DXGI (NVIDIA)" (`present_low_priority`, default 1,
  restart), which sets `low` through `present_environment`. An `extra-env.txt` value wins.
- Applied on Windows with an NVIDIA GPU (vendor 0x10DE) only.
- Start-up line: "Vulkan: graphics queue global priority Low (GOW3_QUEUE_PRIORITY=low)", or "... left at the
  default ... applies on Windows with an NVIDIA GPU only".

## Invariants

- Fixed at device creation: a change applies at the next start.
- Only the graphics queue; the readback (compute) queue keeps the default, so it now outranks graphics.
- Never above the default: high would put our next frame ahead of the layer's copy (worse), and may need privileges.
- NVIDIA documents global priority on Windows with hardware-accelerated GPU scheduling (HAGS) on.

## Interactions

- Other processes' GPU work (video playback, Discord, NVIDIA recording, animated wallpapers) can now get ahead of the
  game: to be checked (regression runs below).
- reflex: plain Reflex (sleep before the present) + low priority is the best measured configuration. Every Reflex
  marker variant was worse (study sections 26-29; that code was removed).
- SDR with Prefer native presents natively: there is no layer copy to protect there; the setting is harmless (no
  measured effect yet).

## History and pitfalls

- Found by the P20 GPU timeline (WPR JitterGpu, DxgKrnl queue packets): the layer's work is submitted by an NVIDIA
  driver thread (no port code in its stacks) on three lockstep contexts; ~1.9 ms beside our frame against 0.26 ms at
  low priority.
- No public source describes this trick (research-dxgi-layer-2026-11-29.md).

## Evidence

HDR10, 237 cap, same in-level spot:

| run | avg | 1% low | 0.1% low | sd |
|---|---|---|---|---|
| Q0, default priority (2026-11-29 18:31) | 215.9 | 165.5 | 152.6 | 0.255 ms |
| Q1, low (16:39) | 226.5 | 209.0 | 188.8 | 0.098 ms |
| Q1-pan, low, while panning (19:57) | 227.1 | 210.1 | 202.6 | 0.110 ms |

- WPR: the layer's work per flip went from 1.97 ms (sd 0.28) to 0.26 ms (sd 0.075); slow flips from 34 / 425 to
  0 / 439.
- Launcher setting built 2026-11-29. Regression runs pending: SDR native at 237; HDR10 at 200 / 119 / 60; HDR10 at
  237 with a video playing in the background.
