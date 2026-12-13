Part of [plan-linux-deck](../plan-linux-deck.md) · section 62

## Cemetery Hill heavier than before (2026-11-08, the user; build `e3112f4`)

The user: Cemetery Hill (the level before the Mausoleum) held 60 before and now has pacing problems; the main menu
gave ~120 FPS and now ~115. Noticed before `e3112f4` too. Their guesses: the Mausoleum fix brought back lighting, or
the CPU side got heavier and the GPU boosts less.

- **Launcher bug, confirmed (log + launcher replay of the Deck's ini):** the first start of `e3112f4` gave the Low
  ini small object shadows 0.01 and refraction 2 (Console's): heavier than intended in this build only. Fix built
  `023cc58` (card `ue4/graphics-quality-sync`), not run; the Deck ini corrected by hand (backup
  `medievil.ini.bak-before-low-fix-20261108`).
- **GPU clock:** `GPU auto, 1040 MHz` during the run; the flat-60 results above were at a fixed 1,200 MHz. The user
  then fixed it at 1,000 MHz for the fog test.
- **Volumetric fog, measured** (live switch at a still spot, 1,000 MHz fixed, uncapped, render scale 67%): off 75.1 FPS
  (13.32 ms), on 73.7 FPS (13.57 ms): ~0.25 ms. A cheaper fog grid (GridPixelSize / GridSizeZ, not in the live list)
  is not worth adding. GPU utilization swung 89-99% with fog off as well.
- **Long frames, found (cause unknown):** every 2-3 Perf lines (~10 s) one frame of 27-31 ms against ~13.3 ms, fog on
  or off, standing still; not aligned with the particle-guard log line. The PC shows a spike every ~5 s too (the
  user, 2026-11-08). Next: one launch with frame stats at the same spot (per-frame GPU time and CPU stages of the long
  frames), then the same on `c7a6a40-keptpages` (before the Mausoleum fix) for the level and the long frames.
