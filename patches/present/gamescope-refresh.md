---
id: gamescope-refresh
title: "Display refresh from the swapchain under gamescope (VK_GOOGLE_display_timing): the Steam Deck's real rate, live"
digest: "Run on the Deck 2026-12-17 (works, the user): under gamescope the display mode is the panel's own rate (90 Hz) whatever the Deck is set to; the swapchain's refresh cycle is asked twice a second and replaces it, and the limiter reads the rate live. Linux only; without the extension nothing changes."
area: present
status: active
platforms: linux
default_windows: off
default_deck: on
origin: ours
class: G
commits:
  - c7119393
files:
  - gpu/shim/gow3gpu.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_swapchain.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_instance.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_instance.h
symbols:
  - Gow3SetDisplayRefresh
  - Gow3DisplayRefreshExact
  - Gow3DisplayRefreshHz
  - Present
switches: []
tests: []
docs: []
depends_on: []
related:
  - "[[deck-preset]]"
checked: 2026-12-17
---
## What it does

The port reads the display's refresh once at start from SDL's current display mode. Under gamescope (the Steam
Deck's Game Mode) that mode is the panel's own (89.887 Hz on the OLED Deck) whatever refresh the Deck is set to, and
the Deck switches the panel to the game's refresh only once the game has focus. So the limits that follow the
refresh (-1 half, -2 / -3, -4 "Display refresh"), "a limit at the refresh is dropped with VSync on" and the VSync
pacing period (`VsyncPacePeriodNs`) all used 90 Hz at a 60 Hz setting.

Now, where the device offers `VK_GOOGLE_display_timing` (gamescope's WSI layer; enabled on non-Windows builds only),
`Swapchain::Present` asks `vkGetRefreshCycleDurationGOOGLE` twice a second and hands the rate to
`Gow3SetDisplayRefresh`; `Gow3DisplayRefreshExact` / `Gow3DisplayRefreshHz` return it in place of the display
mode's. `VideoOutDriver`'s `current_limit` reads both on every evaluation, so a change while the game runs
(Quick Access > refresh rate) is followed. A change prints one line ("GPU: display refresh ... from the swapchain").

## Invariants

- No periodic log line: only a change of the rate prints.
- The query runs on the present thread right after `presentKHR` (the swapchain is externally synchronised there).
- From the swapchain the whole-Hz rate is not raised to 60 (a Deck at 40 / 45 / 50 Hz is that rate); the display
  mode path keeps its 60 Hz floor.

## Evidence

- The Deck, 2026-12-17 (SteamOS, gamescope 3.16.30): the layer `libVkLayer_FROG_gamescope_wsi_x86_64.so` holds
  `vkGetRefreshCycleDurationGOOGLE`; `xrandr` on both Xwayland displays lists 89.89 Hz only; a run's log had SDL's
  89.887 Hz beside "[Gamescope WSI] Swapchain received new refresh cycle: 16.67ms" (issue gamescope-refresh-rate).
- Run on the Deck 2026-12-17 (release AppImage c711939, the Deck at 60 Hz; log docs/data/deck-refresh-1.log): "Vulkan:
  VK_GOOGLE_display_timing enabled", the display mode's "90 Hz (exactly 89.887 Hz)", then "GPU: display refresh
  60.000 Hz from the swapchain". The user: "Looks like it works!"

## History and pitfalls

- Still open: the display mode path reads the primary display, not the window's, and only once.
