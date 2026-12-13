Part of [plan-settings-menu](../plan-settings-menu.md) · section 09

## 9. The reorganisation (2026-11-13, fix built, not run)

**Partly superseded by section 10** (the user's decisions on the report, the same day): the frame buffer size is
restart-only, the menu reads keys only as bound, APPLY & RESTART is Square + Touchpad held 5 s. 9.2, 9.3 and 9.6
below are updated to match; the rest stands.

The user's approved layout: the workbook (`research/docs/data/settings-menu-items.xlsx`, row order = intended
order) with the changes agreed afterwards, and the mockups drawn from it (geometry and texts: the mockup
generator's constants, renames and help texts). Commits on `menu-redesign`: `0bff4d6` (settings shared by the
launcher, run.py and the menu), `33491a9` (Square in the menu's input), `0666928` (the menu).

### 9.1 What changed per tab

Tabs: CONTROLS, DISPLAY, GRAPHICS, PERFORMANCE, OVERLAY. The God of War III cheats (GameTab) keep their code and
have no tab for now. `menu_tab` keeps its number, so a saved tab opens one tab to the right of before, once.

- **CONTROLS**: as before (the workbook's order is the code's).
- **DISPLAY**: -RESOLUTION-: Frame buffer size (was "Output resolution"; `output_resolution`; Match display /
  4K / 1800p / 1440p / 1080p (original) / 720p, any other WxH shows Custom), then Display mode. -FRAME CAP-: Engine
  frame rate (RESTART), Frame rate limit, G-Sync / FreeSync display, Effective limit (info, when it applies).
  -VSYNC-: VSync, Frames queued. -SCALING AND SHARPENING-: Upscale with FSR 1, Anti-aliasing / upscaler, Render
  scale (its two notes when they apply; help shortened to three lines), AMD FSR sharpening, Sharpening (RCAS),
  Sharpening strength. -INFORMATION-: Frame buffer, Render resolution ("W x H (N%)"), Window size, FSR 1,
  Sharpening, Upscaler. "Game resolution now", its buttons and note are gone. Frame buffer size is restart-only
  (section 10): it always carries the RESTART tag.
- **GRAPHICS**: one heading -GRAPHICS QUALITY-: Graphics quality, Preshadows, Effects resolution, the 13 live
  settings, then the 5 restart-only ones with the RESTART tag. Found and fix built: "Deck Optimized" never showed
  (the list stopped at `std::size(UE4QualityKeys)` = 5); it shows now and can be picked: it sets the Deck level's
  graphics settings only (ue4_quality low, as the launcher writes it), not the preset's other settings.
- **PERFORMANCE**: -PERFORMANCE PATCHES-: Single GPU particle pass, Particle flip guard (RESTART), Small buffers
  from VRAM, Lock-free memory map lookups, Cheap memory frees, Cheaper draw binding, Constant ring reuse, Compile
  new shaders in the background, HZB occlusion culling, Skip the decal depth prepass, Texture set memo, GPU data
  without waits, 4K memory sizes, Fewer render pass breaks, Game reads GPU data without waiting, Deferred GPU
  readbacks (the last eight RESTART). A dim note when the single pass is on but the flip guard is not running in
  this start (the pass row is not greyed out: the user may still compare). -DECK TUNED-: the Steam Deck switches,
  all RESTART; on Windows the three that do nothing there (A1, thread priorities, U2) are hidden.
- **OVERLAY**: as before; the "Game hooks" row (God of War III's hooks, always "none" in MediEvil) only shows for
  that game.

Frame and chrome (the mockups' numbers, frame pixels): title 50, tab strip 26 with 38 px icons; the frame's width
as before (86% of the height) and its straight middle (rows 300-600 of `frame_options.png`) stretched so it fills
92% of the height; rows 38 / text 26, info rows 30 / 23, headings 26; the list from 224 to 636 (plus the stretch),
the help (22 px, three lines) under it, the prompt bar inside the frame's bottom at 722 (34 px icons, 26 px labels),
clear of the title screen's copyright line; an 80% black dim over the whole screen behind the frame (the game's
pause menu stays drawn under it). The RESTART tag is small, dim, letter-spaced, in a rounded outline just left of
the value column. The list shows whole items only: its drawing is cut at the bottom of the last item that fits and
the top of the first one wholly in view, and rows outside the shown band take no clicks.

### 9.2 Restart, input, scroll bar

- The pinned "N changes need a restart" row is gone. While a restart-only change waits, the prompt bar has a fourth
  prompt: "[Square]+[Touchpad] HOLD: APPLY & RESTART" (section 10.3).
- The menu's input is the PS buttons as bound in the launcher, nothing more (section 10.2).
- The scroll bar takes the mouse (found by the user after T-SM2): a 16 px area over it, submitted before the rows
  so it gets the hover; a click on the track centres the thumb there, the thumb drags; the wheel as before. It
  brightens while hovered.

### 9.3 Frame buffer size: live switch against a start at that size (why it is restart-only now)

Built first as a live switch (`0666928`), made restart-only the same day (section 10.1). What starting at a size
does (run.py, `graphics_options.output_environment`, `ue4_override`) and what a live r.SetRes would not have got:

| At start | Live switch |
|---|---|
| "Boot display size WxH" rodata patch (or "4K display metrics at boot"): UE4's cached display metrics and work area, the game window, viewport, backbuffers, Slate geometry and UMG DPI start at the size (study-boot-resolution.md, I1) | Only the render targets and backbuffers are made again. The cached metrics and the hit-test grid of the game's own menus stay at the boot size: **I1 again** (the game's menus did not navigate at 4K after a live switch from 1080p; fixed by booting at the size). Any size other than the boot size, larger or smaller [smaller inferred]. Until the next start. |
| VideoOut at the size (`GOW3_INTERNAL_WIDTH/HEIGHT`) | Stays at the boot size [inferred: the game registers its buffers at boot]; the presenter scales what the game draws (Information > Frame buffer shows what it draws now). |
| Above 1080p: the 512 MB framebuffer pool patch forced, and `GOW3_DMEM_MB=7104` (4K memory sizes) | The memory is sized at boot (the game pools all direct memory once). From a 1080p start a live 4K switch runs in the PS4's memory pool (5,056 MiB): what `perf_4k_memory=0` gives at 4K, texture reloads on small camera moves, no crash known. The pool patch is in the default selection at every size; **unticked** (launcher > Patches, possible at 1080p and below) the stock 128 MB pool ran out on a live 4K switch: crash. |
| Render scale above 100% at that size | 1800p at 200% needed 6400x3600 targets and crashed (upstream `783b25a`). |
| Finer occlusion culling decided from the start's scene (up to 1280x800: on) | Kept: a 720p start switched to 4K keeps the full-size HZB (a 4096x4096 pyramid for nothing); a large start switched to 720p goes without it. |
| r.SetRes found per eboot (`GOW3_UE4_SETRES_CVAR`) | Without it nothing switches. |

The first build handled three of these cases (`OutputRestartReason`); the user then made every change restart-only
(section 10.1), which avoids all of them: the game always boots at the chosen size.

### 9.4 Particle flip guard, single particle pass, Deck switches

- Particle flip guard moved out of the Deck switches into the performance patches: `perf_particle_flip_guard`
  (run.py sets `GOW3_PARTICLE_FLIP_GUARD=1` through `PERF_ON_SWITCHES`), shown under Single GPU particle pass in
  the menu and the launcher, RESTART. **On by default** (the coordinator, 2026-11-13: the user reports a thorough
  PC test, performance unchanged, no torch / crypt floor glitch with the single pass). On in Deck Optimized.
- **Single GPU particle pass on by default** too (the user's decision, 2026-11-13): `PERF_DEFAULT_OFF` is empty;
  without a key run.py exports no `GOW3_PARTICLE_FIXED_STEP`, so the pak's `r.GPUParticle.FixDeltaSeconds=0` and
  the runtime's start value agree (single-particle-pass invariant). An explicit `perf_particle_single_pass=0` stays
  off. Help: it needs Particle flip guard.
- **Deck switch storage: medievil.ini** (`deck_<key>=0/1`, off by default, 1 in Deck Optimized). Why: the menu and
  "Apply and restart" must change them, and a restart only re-derives what run.py derives (LANDMINES 12); the
  launcher's settings.json reached the game only as variables the launcher set, which a restart inherits unchanged.
  Now: `graphics_options.DECK_SWITCH_ITEMS` / `deck_environment` (run.py sets the variables, a variable already set
  wins, Linux-only ones never on Windows, logged "Deck switches: ..."), `gow3_settings.h DeckSwitches` (the same
  table, a test checks), the launcher's rows bound to the same keys (the checkbox now means "all on" and sets all).
  Migration: `migrate_deck_switches` (launcher start, `--play` too) writes an old `deck_switches=true` into the
  keys (unchecked ones 0; an unchecked particle_flip_guard becomes `perf_particle_flip_guard=0`, an explicit off),
  then drops both keys from settings.json; `deck_switches=false` writes nothing (the defaults apply).

### 9.5 Polish fixes and the workbook's oddities

- Found and fix built: VSync differed between menu and launcher: the launcher marked its VSync row "applies at next
  start" though On / Off switch live in the game; only its two fixed modes need a start (row no longer marked, hint
  says so). In the menu VSync is greyed out with an explanation while the launcher fixes the present mode
  (`GOW3_PRESENT_MODE`), where the switch had no effect.
- Found and fix built: launcher help texts: Upscale with FSR 1 named the old "Render resolution 720p"; the
  performance patches' note said every patch applies at the next start (several switch live in the menu); the single
  pass's hint said only "off by default: torches".
- Found and fix built: God of War III text in MediEvil: Upscale with FSR 1's "Render resolution 720p + FSR 1" (kept
  for that game only) and the "Game hooks" row.
- Not done: the overlay preview box (Overlay tab) is a child window and is not cut to whole rows with the list.

### 9.6 Tests for the user (each launch needs the user's go)

Back up medievil.ini first; note `button_prompts`, the launcher's binds (Controls) and whether a pad is connected.

- **T-SM4 Look (Windows, 4K).** Open the menu: smaller title, the frame to ~95% of the screen bottom, prompts
  inside the frame above the copyright line, the help under the list, the game dimmed behind. Every tab against the
  mockups; RESTART tags only on restart-only rows (Frame buffer size always); while scrolling no half row at the top
  or bottom. F12 each tab.
- **T-SM5 Frame buffer size (restart-only).** Display > Frame buffer size 1440p: nothing switches now, RESTART tag,
  the APPLY & RESTART prompt appears. Hold it (T-SM7): the game restarts and the log says "Output resolution:
  2560x1440"; the game's own menus navigate at that size. Back to the old size the same way.
- **T-SM6 Binds and fallbacks.** With the launcher's default keys: I / K / J / L and the arrows move and change,
  Space and Enter (and keypad Enter) change, Left Shift and Esc close, 1 / 3 switch tabs; Backspace, Q, E and Tab
  alone do nothing (E and Tab only as Square / Touchpad, the restart hold). Bind an arrow to Square in the launcher:
  that arrow is Square in the menu, not a direction. Rebind Cross to another key: it works and its glyph shows in the
  prompt bar (never the fallback keys). A non-left mouse button bound to Circle closes; left click, wheel and the
  scroll bar work on the menu itself. The Load list (title screen) the same way: binds, arrows, Enter, Esc.
- **T-SM7 APPLY & RESTART held.** Change Engine frame rate: "[Square]+[Touchpad] HOLD: APPLY & RESTART" appears.
  Hold Square + Touchpad (pad: Square + Share / Create; keys: E + Tab): the prompt fills over 5 s, the help says
  keep holding; let go at 3 s: it empties, nothing happens; hold the full 5 s: the game restarts with the new
  value. Also holding the left mouse button on the prompt. Square or Touchpad alone does nothing.
- **T-SM8 Scroll bar.** Performance tab: wheel; click the track below the thumb (jumps), drag the thumb; the bar
  brightens under the mouse.
- **T-SM9 Graphics quality.** With the launcher's Deck Optimized chosen the row reads Deck Optimized; pick Low, then
  Deck Optimized in the menu: the settings follow; the five RESTART rows count as restart changes.
- **T-SM10 Deck switches and the guard.** Performance > Deck tuned: seven rows on Windows. Turn one on, APPLY &
  RESTART: the log's "Deck switches: 1 on: ..."; the launcher's Performance page shows it ticked. With an old
  settings.json (`deck_switches: true`), the launcher's first start moves them into medievil.ini.
- **T-SM11 New defaults and the one-time update (PC).** A copy of an ini with `perf_particle_single_pass=0`,
  `stale_readback=0` and no `settings_version`: the first start logs "Settings: one-time update to settings_version
  2: ...", the pass, the flip guard and stale readbacks are on (an ini already at version 1, like the user's: only
  stale readbacks); the Hall of Heroes lighting stays right (readback-first-wait) (log: guard installed, no `GOW3_PARTICLE_FIXED_STEP`); the lone torch and Dan's crypt floor look
  right (T-0102-1's spots); frame times as before. Turn the pass off in the menu, restart: it stays off.
- **T-SM16 Prompt glyphs.** PlayStation style, default binds: the restart prompt shows Square + SHARE, and the
  game's own HUD prompts that show the touchpad show SHARE too; rebind Cross to the Circle button on the pad: both
  show Circle there. Keyboard style: E + Tab; with a mouse button bound to Square and "Prefer mouse binds", its
  mouse icon.
- **T-SM12 Load list** (T-SV5's look; input now as T-SM6: binds and the arrows / Enter / Esc fallbacks, Square
  for the details as bound, prompts in the bound glyphs). **T-SM13 Plain look** (rename `user/cache/game_ui`: the
  ImGui menu, the new tabs, the held restart button). **T-SM14 Steam Deck** (1280x800: text size, help lines,
  prompts inside the frame, all of T-SM3's pad steps, Deck tuned shows all ten; Steam Input's mapping of the
  touchpad / Share for T-SM7). **T-SM15 Custom combo** (`GOW3_MENU_PAD=back+start`).

### 9.7 State

See section 10.6.
