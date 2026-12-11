---
id: vk-validation-report
title: Vulkan validation report: every distinct message once with object names, the layer's duplicate limit off under synchronization validation
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: D
commits:
files: gpu/shadps4/video_core/renderer_vulkan/vk_platform.cpp
symbols: DebugUtilsCallback, CreateInstance
switches: GOW3_VK_VALIDATION, GOW3_VK_VALIDATION_SYNC
tests:
docs: plan-gpu-profiling.md
related: gs-nan-position
checked:
---
## What it does

`GOW3_VK_VALIDATION=1` loads the Khronos validation layer (`VK_ADD_LAYER_PATH=C:\msys64\clang64\bin` in
extra-env.txt); `GOW3_VK_VALIDATION_SYNC=1` adds synchronization validation (hazards between commands). With
synchronization validation the layer's duplicate limit (10 per message ID) is off and its extra properties are on,
and `DebugUtilsCallback` reports each distinct message once: its text with numbers masked plus the images and
buffers it names is the key; the line carries every object with its name (dev builds name objects) and the time
since the first message, then a line at 10, 100, 1,000 ... repeats. At most 8,192 distinct kinds.

## Invariants

- Object names exist only in dev builds (`SetObjectName` is compiled out of release): run validation with the dev
  build to see which image or buffer a message is about.
- Validation is slow (a slideshow on the map) and teardown can hang for minutes at exit: never a performance run.

## Interactions

- Off (no layer) unless the switch is set; the callback and the settings do nothing then.

## History and pitfalls

- 2026-12-11: the first synchronization validation run (the map fog wedge) stopped reporting each message ID after
  10 during start-up: map-time hazards were dropped, and release-build messages named images only by handle.

## Evidence

- Start-up findings of that run (images unnamed): a layout transition after a render pass without waiting for its
  attachment stores (SYNC-HAZARD-WRITE-AFTER-WRITE), `vkCmdClearColorImage` on an image without TRANSFER_DST usage
  (VUID-vkCmdClearColorImage-image-00002), a sampled image in GENERAL while the draw expects SHADER_READ_ONLY
  (VUID-vkCmdDraw-None-09600), and WRITE_AFTER_PRESENT on the swapchain images. Report built 2026-12-11 01:08.
