Part of [study-forks-survey](../study-forks-survey.md) · section 01

## Answer

Ranked by value to us. Tags: **PC** / **Deck** / **both**, and **new** (we lack it) / **have** / **partly**.

1. **Porticus's FSR on the UE4 upscaler (upstream PR #61, open) is our motion-vector frame map, done.** [PC + both] **new**
   - It hooks UE4's own TAAU compute pass and feeds its inputs to FSR 3.1.5 or FSR 4.1.1, and to FSR 3.1.6 frame
     generation with a HUD-less frame and paced presents. Commits `82cb58e`, `9620962`, `d3a3e45` [code].
   - It already has what [plan-ue4-motion-vectors.md](../plan-ue4-motion-vectors.md) M0 ("map a UE4 frame") and
     [plan-fsr-frame-generation.md](../plan-fsr-frame-generation.md) F0 ask for. Neither is in our docs or code. It gives:
     - the TAAU shader hashes;
     - the View uniform buffer's size and float offsets (`ClipToPrevClip`, `TemporalAAJitter`, view rect, projection);
     - the velocity decode;
     - the HUD-less capture point (section 2.1).
   - Tested only on Linux with an RX 9070 XT (RADV): 60 FPS at Quality 1281x721 to 1080p, frame generation reaching
     120 at a real 120 Hz [msg]. Windows: CI build only. NVIDIA: never run.
2. **AvPlayer thread joins (dvilelaf, upstream PR #68, open): the better of two fixes for one hang. Neither of our
   branches has it.** [both] **new**
   - The hang: after the first movie on Linux (black screen, sound goes on), and on the world map after a level
     (spacepepperoni's `0ddcabc`).
   - It also fits three upstream reports [inferred]: #50 (map softlock, Windows build under Proton on a Deck), #60
     (freeze on "restart level" / "quit to map") and #59 (black screen on the second start).
   - On Windows the same race is the "HLE thread: join failed" line in our PC logs [log]. There the fallback can wait
     up to 5 s (`threads.h` `Join()`).
   - PR #68 is more complete than spacepepperoni's version [code]. Section 4 compares them.
3. **Torch flames missing on a cold pipeline cache (Porticus, upstream PR #52, open).** [both] **new**
   - UE4 writes its particle curve texture once, at level load. With async compiles, 80 of the 84 injection draws
     were skipped, so the flames got a zero size [msg].
   - The fix: two programs (vs `0x113f0c20873a7659`, ps `0x1b1e7c76d6a281d3`) always compile synchronously. It is
     ~15 lines in `vk_pipeline_cache.cpp`.
   - Our `lab` has the same async path with no exception [code]. On the Deck every new build starts with a cold
     cache [inferred].
   - spacepepperoni took it (`c758207`), then reverted it (`7f69812`, 10-28) with no reason given. It was not
     re-applied with the six runtime commits reverted the same day (section 3).
4. **Credit fix for `deck-lab`: Porticus wrote D1, D2, D4 and D5, not spacepepperoni.** [Deck] **have**
   - `deck-lab`'s `02c15bf` (D1), `471913a` (D2), `b7e947d` (D4) and `0b32271` (D5) credit spacepepperoni hashes.
   - Those hashes are cherry-picks of Porticus's upstream PR #57 (branch `perf-frame-rate`). The `git patch-id`s are
     identical [code], and the author field of `029ee2a` and the five others is Porticus.
   - PR #57 has the original numbers: Linux RDNA3, 1440p Ultra, graveyard heavy 56-58 to 86-88 FPS, light 75-83 to
     118 [msg]. Two parts of #57 are not on `deck-lab`: the address-indexed region cache (`e06072e`) and the
     per-chunk first-free index (`f9d0bb8`). We have R1 and R3 for those.
5. **spacepepperoni's newest commit (after our study): the Deck preset must keep ambient occlusion and SSR.**
   [Deck] **mostly have**
   - `ef5d3cf`: with `low`'s `r.AmbientOcclusionLevels=0` / `r.SSR.Quality=0`, the Asylum rooms came out shiny
     and over-bright, and the lava room was "lit like daylight" [msg].
   - With UE4's defaults (`-1`, `3`) the rooms look right and the Deck held 30 FPS [msg].
   - Our "Deck Optimized" preset (`aec4e33`) boots `low`, but its live options set `ambient_occlusion=2`,
     `reflections=1` and `volumetric_fog=1` (`launcher/medievil_launcher.py:675`, `gow3_settings.h:243-251`) [code].
     So AO and SSR are on, at lower levels than theirs. Whether SSR at 1 is enough for the Asylum is untested.
   - Two of their Low-preset fixes still apply to our preset [inferred]:
     - view distance 0.7: props vanish under the top-down camera (`fbef777`);
     - sun shadows at 1024 / filter 1: shadows jump while the camera follows Dan (`b136400`).

     See section 8.
6. **Pads plugged in after start (Porticus, upstream PR #64, open).** [both] **new** for hotplug, **have** cursor hide
   - `SDL_HINT_JOYSTICK_THREAD` gives SDL its own thread for device messages on Windows, because the thread that
     started the gamepad subsystem may never pump messages.
   - In a container it also sets the udev-less hints.
   - Our pointer hiding is Bloodborne's (`window.cpp:218-231`), so we have that part.
7. **Trophies (Porticus, branch `trophies`, no PR).** [both] **new**, feature: an unlock notice, an in-game list on
   F8 / R3+R2, a launcher page, and `trophies.dat`. Port of gow3_pc's system. Its texts are "copied from trophy sites"
   [msg]: check where they come from before taking them.
8. **Smaller items**: each is either **have**, **partly**, or low value:
   - Porticus's `t.MaxFPS` lift (`78234ca`, PR #57). We **have** it as a pak edit (`3cf6d69`).
   - TheRhysWyrill's AppImage CI with a 5-distro smoke test. **Partly**.
   - nydal91's exact depth bias through `VK_EXT_depth_bias_control`. Unproven by its own author.
   - nydal91's shadow-flicker cvar tests for AMD. A diagnostic list for #40.
   - Porticus's Xbox glyphs (PR #31). The maintainer's review is a useful checklist for our runtime-switch plan.
   - dvilelaf's Mesa 25.0 note. Our Deck runs RADV 26.2, so it does not apply.

**Why the spacepepperoni fork fixes effects we don't see** (section 8 reviews all 8 merged PRs). There are three
causes, none of them the 30 FPS rate itself:
- **Upstream's `low` preset.** Their Deck mode runs it: AO, SSR and fog off, view distance 0.7, unfiltered 1024 sun
  shadows. The PC never uses `low`.
- **Missing renderer fixes.** Their base lacks `lab`'s V4 stencil-plane copy, which fixed our box shadows (their
  "dark square around Dan"), and our data-path fixes (D2, twins, page downloads) for stale light colours.
- **Their own experiments.** Frame-wait serving and mapped arenas broke lighting until later PRs undid them.

The 30 FPS target explains only pacing workarounds: the fixed game clock, movies stepped to 60, physics substeps.
The user's PC playthroughs (several 3-4 hour sessions through those levels, the items acquired) show none of the
fork's effect glitches on our build (the user, 2026-11-05); see the caveat in 8.2.

**Conflicts with our findings:**
- **Audio.** No fork other than spacepepperoni touches audio. spacepepperoni reports 8 channels
  (`58a7e18`), which [study-wwise-stereo-mix.md](../study-wwise-stereo-mix.md) says would make Wwise mix 7.1 and cost
  Deck CPU. Keep reporting 2.
- **FSR 1.** PR #61 removes the "FSR 1" option in `d3a3e45`, saying temporal upscaling does better. Our FSR 1 + RCAS
  path is used, so do not take that part.
- **Depth layout.** Nothing new on spacepepperoni's depth-layout revert warning (study-fork-spacepepperoni.md
  "warning").
