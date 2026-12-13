---
id: live-graphics-options
title: "Live graphics options: the settings switched in the game through their console variables (Preset removed 2026-11-08)"
digest: Generated from graphics_options.py (Preset gone since 2026-11-08); values over 15 characters are dropped silently; each cvar needs a checked site per build.
area: ue4
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - 6fa68196f5
  - 3cea271054
files:
  - gpu/shim/gow3_settings.h
  - gpu/shim/gow3_settings.cpp
  - gpu/shim/gow3_overlay.cpp
  - src/runtime_extra.c
  - scripts/ue4_override.py
  - run.py
  - launcher/medievil_launcher.py
symbols:
  - UE4LiveOption
  - UE4LiveOptions
  - UE4LiveCount
  - RequestUE4Live
  - ue4_live
  - ue4_cvars
  - preset_cvars
  - preset_values
  - LIVE_CVARS
  - LIVE_ENGINE_DEFAULTS
switches: []
tests: []
docs:
  - plan-live-switches.md#mechanism-built
  - plan-live-switches.md#done
  - study-live-switches.md#summary
  - study-live-switches.md#ue4-console-variables-objects-for-ue4_cvars-cusa11227-0100
  - fix-inventory/fix-inventory-08-medievil-specific.md
depends_on:
  - "[[preshadows-live]]"
related:
  - "[[graphics-quality-sync]]"
  - "[[effects-resolution]]"
  - "[[launcher-graphics-page]]"
  - "[[deck-preset]]"
  - "[[live-render-scale]]"
  - "[[force-aniso]]"
  - "[[single-particle-pass]]"
checked: 2026-11-07
---
## What it does

`UE4LiveOptions` (gow3_settings.h), generated from `scripts/graphics_options.py` `GRAPHICS_SETTINGS` since
`a75f7a0` (2026-11-08, graphics-quality-sync; test_launcher_controls.py compares them): 18 options. 13 are live,
each 1-2 cvars (16 in all, rows in `ue4_cvars[]` for 01.00 and 01.02): shadow resolution (Min/MaxResolution),
shadow distance (DistanceScale + CSM.MaxCascades), shadow filtering, view distance, level of detail (static mesh +
foliage), AO, SSR, volumetric fog, motion blur, depth of field, bloom, lens flares, chromatic aberration. The other
5 (small object shadows, sun and moon shadow resolution, foliage and grass density, texture filtering, refraction)
apply at the next start. A menu change of a live option calls `RequestUE4Live` -> `runtime_ue4_request_cvar`. At
start run.py writes every setting into the override pak, so `Load()` requests none of them. Before `a75f7a0`: 13
options, choice 0 "Preset" restored the boot preset through `GOW3_UE4_PRESET_CVARS` (from
`ue4_override.preset_cvars`), and `Load()` requested every non-Preset ini value at start. `3cea271` put the 13 on
the launcher's Performance page.

## Invariants

- `static_assert(UE4LiveCount == ... ue4_live)` ties the table to `Values::ue4_live` (18). `LIVE_CVARS` /
  `preset_cvars` (ue4_override.py) served the Preset choice and have no caller since `a75f7a0`.
- Values fit `ue4_cvar_values[16]` (15 characters, as the header says); a longer value is silently dropped.
- Each cvar's object and 7-byte registration site per build; a mismatch logs "unavailable" and the boot value stays
  (the same checks as preshadows-live).
- The ini keys use the option `tokens` ("256", "dynamic", ...); a missing key, "preset" or an unknown token
  takes the quality level's choice (`UE4LevelChoice` in `Load`); tokens from before 2026-11-08 that mean another
  choice now are translated (`LEGACY_TOKENS`).
- Live switching keeps each variable's SetBy (`ue4_set_cvar`); a later scalability / device-profile apply by the
  game could override a live value (not seen; not tested one by one).
- Assumption (class M): each of the 16 cvars takes effect when set at run time (study-live-switches, per option,
  mostly [I]); not checked in game one by one.

## Interactions

- preshadows-live: the mechanism (`ue4_cvars[]`, pad-poll apply) it extends.
- effects-resolution, live-render-scale, single-particle-pass: other users of the same queue.
- deck-preset: sets 12 of the 13 (shadows 256 / short / 1, view 0.7, LOD low, AO 2, SSR 1, fog 1, motion blur 0,
  DoF 0, bloom 2, flares 0; chromatic aberration "preset"); they apply at start through `Load()`.
- launcher-graphics-page: the launcher side of `3cea271` (labels and keys must match `UE4LiveOptions`).
- force-aniso (16x anisotropic filtering) shipped in `6fa6819` too; it is port-side, not a cvar.

## Evidence

- None measured: a feature. Not yet verified one by one in game (plan-live-switches.md "Done": "the user tests
  them one by one"). Sites checked against both eboots (each lea loads the cvar's name).

## History and pitfalls

- **2026-11-08 (`a75f7a0`, graphics-quality-sync):** "Preset" (choice 0) and `GOW3_UE4_PRESET_CVARS` are gone; every
  option holds a real value, the table has 18 options (5 not live), generated from scripts/graphics_options.py.
- The High / Ultra presets' `r.Shadow.MaxResolution` / `DistanceScale` / `CSM.MaxCascades` were overwritten by the
  local / sun shadow tables (`LOCAL_SHADOWS`, `SUN_SHADOWS` applied last in `preset_values`). The code agrees with
  plan-live-switches.md: `6fa6819` ("presets cleaned up") removed the dead entries (`QUALITY['high' / 'ultra']` no
  longer set them; no applied value changed). plan-work-queue.md's "open" row for it is stale.
- `sg.*` scalability groups are not a shortcut: the pak and PS4Engine.ini outrank them (study).
- 2026-12-13: What it does and Invariants (choice 0 "Preset", `GOW3_UE4_PRESET_CVARS`, the `LIVE_CVARS` rule,
  unknown token = Preset, 13 options, "the header says 7 characters") corrected to the code since `a75f7a0`
  (gow3_settings.h `UE4LiveOptions`: 18, 13 live; gow3_settings.cpp `Load` / parsing; graphics_options.py
  `LEGACY_TOKENS`, gpu-profiling; this card's 2026-11-08 History entry).
