---
id: gamescope-refresh-rate
kind: issue
title: "Steam Deck / gamescope: the display refresh is read as the panel's 90 Hz while the Deck runs at 60 Hz, so the limits that follow the refresh are wrong"
state: in progress
opened: 2026-12-17
updated: 2026-12-17
aliases:
  - deck refresh 90
cards:
  - "[[deck-preset]]"
---
## Now (2026-12-17)

The user, 2026-12-17: on the Steam Deck the frame limits that sit below the display refresh do not work: the port
always assumes 90 Hz, also when the Deck's display is set to 60 Hz; possibly the same on other displays set to 60 Hz
that support more.

Confirmed in a Deck log (Evidence): SDL reports the panel mode (89.887 Hz) while gamescope's own layer reports a
16.67 ms refresh cycle. The port reads the refresh once at start from `SDL_GetCurrentDisplayMode(
SDL_GetPrimaryDisplay())` (`Gow3DisplayRefreshExact`, gpu/shim/gow3gpu.cpp) and derives from it the limit choices
-1 (half), -2 / -3 (VRR rules or the refresh itself), -4 (display refresh), the vblank rate and the VSync pacing
period. The Deck preset's explicit 60 FPS limit is not affected.

Not a regression of the 2026-12 work (the whole-Hz read is older; the exact period came with issue #9's fix).

2026-12-17: gamescope offers `VK_GOOGLE_display_timing` (checked on the Deck); fix built (c7119393, card
gamescope-refresh): the swapchain's refresh cycle replaces the display mode's rate, live. Run on the Deck 2026-12-17: 60.000 Hz from the swapchain; the user: it works.

To do (item 1 answered by the above):
1. On the Deck (it was asleep when this was written): what gamescope offers a client for the real refresh. To check,
   not assumed: `VK_GOOGLE_display_timing` (`vkGetRefreshCycleDurationGOOGLE`) in the gamescope WSI layer
   (`strings` on `libVkLayer_FROG_gamescope_wsi_x86_64.so`), a root-window property (`xprop -root | grep -i
   gamescope`), or measuring it from Fifo present times.
2. Separately: the read uses the primary display, not the display the window is on (wrong on a second monitor with
   another rate), and only once (a mode change while running is missed).
3. Windows with a 60 Hz desktop mode on a faster panel: SDL's current mode should already be 60 there (inferred,
   not tested).

## Evidence

- `docs/data/deck-pool-fixes-hash-1.log` (2026-12-16, the user's Deck at its 60 Hz setting): line 88 "GPU: vblank
  follows the display refresh rate, 90 Hz (exactly 89.887 Hz)", line 92 "[Gamescope WSI] Swapchain received new
  refresh cycle: 16.67ms".

## Timeline

- 2026-12-17: reported by the user while reviewing the 2.5.3 change list.
