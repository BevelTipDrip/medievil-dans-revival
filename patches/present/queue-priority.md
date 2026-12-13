---
id: queue-priority
title: The graphics queue below the default GPU priority on Windows + NVIDIA, so NVIDIA's DXGI present layer runs first (present_low_priority, GOW3_QUEUE_PRIORITY)
digest: Never raise the graphics queue above default (it must yield to the DXGI layer's copy); set at device creation; other apps' GPU work now goes first.
area: present
status: active
platforms: windows
default_windows: on
default_deck: off
origin: ours
class: G
commits: []
files:
  - gpu/shadps4/video_core/renderer_vulkan/vk_instance.cpp
  - scripts/graphics_options.py
  - launcher/medievil_launcher.py
  - tests/test_graphics_options.py
symbols:
  - global_priority
  - use_global_priority
  - PRESENT_FLAGS
  - present_environment
switches:
  - GOW3_QUEUE_PRIORITY
  - present_low_priority
tests:
  - P20
docs:
  - study-p20-60fps-pacing.md
  - research-dxgi-layer-2026-11-29.md
depends_on: []
related:
  - "[[hdr-present-path-tests]]"
  - "[[reflex]]"
  - "[[inline-present]]"
  - "[[hdr-output]]"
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

- 2026-12-03 (the user, 237 cap, Reflex, G-Sync, `present_low_priority=1`): small regular frame-time blips (about one a
  second, visible as camera judder) came from a VLC window playing in the background; they stopped when VLC was
  closed. The trade-off of this setting: any other application drawing on the GPU at the default priority (video
  players, browser video) goes ahead of our frames. Close such applications before judging pacing.
- 2026-12-05 (not this setting's doing; noted here with the VLC case): bursts of ~0.7 ms longer frames exactly 100 ms
  apart, 2-9 at a time every 1-8 s, GPU time normal (late on the CPU side), with or without PresentMon. Cause (the
  user): VS Code hung in extension start-up (the C# tooling waiting to install a .NET SDK), system interrupts at 2-4 %,
  VS Code at 3-4 % CPU instead of < 0.5 %. Check Task Manager for busy background processes before a pacing run.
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
- Launcher setting built 2026-11-29 (`9ba5473`). Run through the setting (default on, no extra-env):
  `pm/reg-hdr237-setting-20261129-210745`, HDR10 237. While panning: 223.3 average, 1% low 208.1, 0.1% low 203.1,
  sd 0.108 ms, no frame over 5.3 ms in any 5 s window. The same pacing as Q1-pan; the average is 4 lower, as is
  usual between runs (the setting acts once, at device creation). **Verified.**
- Background GPU load (another program's GPU work getting ahead of the game): **skipped**. There is no second
  screen; a hidden or minimised video does not render. NVIDIA Instant Replay / recording would be the realistic
  case. Untested risk.
- Regression runs 2026-11-29 21:07-21:18 (237 / 200 / 141 / 119 / 60, HDR10, standing still) had **RTSS on**: present
  call 0.17-0.22 ms against ~0.12 without overlays, and 2-4x the on-screen sd of the overlay-free references. Not
  usable for this comparison.
- **Clean check, 119 cap, RTSS off** (`pm/reg1-hdr119-Regression-noRTSS-20261130-001807`): on-screen sd 51 us, 1% low
  116.9, 0.1% low 116.3. The overlay-free default-priority reference (11-28): 51 us, 116.9, 113.2. Presents sd 13 us
  in both. **No regression where the GPU has headroom.** On by default stays.
- Not run: SDR native at 237 (on / off); background GPU load (skipped).
