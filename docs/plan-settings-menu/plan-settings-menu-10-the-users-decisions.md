Part of [plan-settings-menu](../plan-settings-menu.md) · section 10

## 10. The user's decisions on the report (2026-11-13, fix built, not run)

### 10.1 Frame buffer size: restart-only

The live switch existed only because the original 4K implementation broke the game's menus (I1); a start at the
size has none of 9.3's gaps. Now a change only saves `output_resolution` and counts as a restart change
(`Gow3Settings::OutputNeedsRestart`: the value differs from the start's, custom WxH included); the row always shows
RESTART; help: "... Match display for a sharp 1:1 image. Applies at the next start." Removed: the overlay's
`RequestOutput`, `ApplyOutput` and its 0.5 s debounce and close-menu apply, `OutputRestartReason`, `OutputSize`,
the desktop size it needed. `runtime_ue4_request_setres` (src/runtime_extra.c) is left in place, unused: the menu
was its only caller (the start path `GOW3_UE4_SETRES` calls `ue4_setres` directly).

### 10.2 Menu input: the launcher's binds only

**Updated (the user, later the same day):** the arrows (D-pad) and Enter / keypad Enter (Cross) stay as standard
fallbacks in both menus, the Load list follows the same rules, and a bind wins over a fallback (an arrow bound to
Square is Square). "A bind wins" counts binds to the menus' buttons only: Enter is bound to Options by default,
which the menus do not use, so Enter is Cross there. Prompts always show the bound glyphs, never the fallbacks.

A key or mouse button does in the menu what the PS button it is bound to does (pad, keys, mouse as mapped:
`menu_buttons`), and the prompts show that bind's glyph (`prompts/style/`, written by `ue4_glyphs.overlay_prompts`
in the launcher's prompt style). Every hard-coded key found, and what happened to it:

| Where | Key | Did | Now |
|---|---|---|---|
| runtime_pad.c `menu_keys` | Up / Down / Left / Right | D-pad | **kept as a fallback** (removed, then restored by the user): only while the key is not bound to a menu button |
| runtime_pad.c `menu_keys` | Enter, keypad Enter | Cross | **kept as a fallback**, same rule |
| runtime_pad.c `menu_keys` | Backspace | Circle | removed (Circle: Left Shift) |
| runtime_pad.c `menu_keys` | Q / E | L1 / R1 | removed (L1 / R1: 1 / 3) |
| runtime_pad.c `menu_keys` | Tab | Square (added in `33491a9`) | removed; Tab is the Touchpad's default bind |
| runtime_pad.c `menu_keys` | Esc | Circle | **kept** as a fallback, same rule |
| runtime_pad.c `menu_mouse_buttons` | non-left mouse buttons | Circle / L1 / R1 / Square only | every menu button as bound; the left button stays the pointer's |
| runtime_pad.c `sample_host` (game input) | Tab | touched the pad (left) whatever the binds said | now the Touchpad's default bind in `key_map` (same effect by default; a rebind or "none" in the launcher now really moves or removes it) |
| gow3_overlay.cpp `HandleEvent` fallback (only without the runtime's poll) | arrows, Enter, Esc, Q, E, Tab | menu buttons | the arrows, Enter and Esc; the pad fallback (raw SDL buttons as the default map) kept, unreachable in the game |
| gow3_overlay.cpp | the menu key (Insert / `GOW3_MENU_KEY`), F8-F12 | open / close; global hotkeys | kept: no PS button (the pad's equivalent is the L2+R3 combo) |
| runtime_pad.c `menu_buttons` | the left stick | D-pad | kept (a stick, not a key; the Load list reads it too) |
| runtime_pad.c `sample_host` (game input) | Backspace, W / A / S / D, arrows | touchpad right half, left stick, right stick | unchanged: game input with no PS button of their own, not read by the menu |
| gow3_overlay.cpp `HandleChoiceEvent` (Load list) | Tab, Up / W, Down / S, Enter / Space, Esc / Backspace | details, move, accept, cancel | **the settings menu's rules** (the user): the list's poll (`list_buttons`) adds the same fallbacks (`menu_fixed_keys`) to its binds; key events act no more while that poll runs (they doubled bound keys); without it only the arrows, Enter and Esc. Tab, W, S, Space and Backspace are no fixed keys there now. Its mouse binds still count from every button, the left one included (the list has no pointer) |

### 10.3 APPLY & RESTART: Square + Touchpad held 5 s

"Select" in the port is the PS4 **Touchpad** button (the user's launcher: Touchpad = keyboard Tab, controller
"Share / Create"; runtime_pad.c `pad_map`: `SDL_GAMEPAD_BUTTON_BACK` and the DualSense touchpad both press it).
While restart-only changes wait, holding Square + Touchpad together (pad, or the keys / mouse buttons bound to them,
E + Tab by default) for 5 s restarts the game (`RestartHoldStep`, every presented frame); letting go of either
cancels; Square or Touchpad alone does nothing; a combination held when the menu opened waits for release. The
prompt bar shows "[Square]+[Touchpad] HOLD: APPLY & RESTART" (the Touchpad glyph in the prompt style:
`prompts/style/Touchpad.png`, new in `overlay_prompts`, fallback the game's `PS4_Touch_Pad.png`), filled in gold over
the 5 s; the help reads "Keep holding ...". **Also built (the optional part):** holding the left mouse button on that
prompt for 5 s does the same. The plain look has a "Hold Square + Touchpad 5 s (or hold here)" button. The arm /
confirm of 9.2's first build is gone.

### 10.4 One-time update of older medievil.ini files (settings_version)

The launcher writes every key it knows with its default, so an install from before a default changed keeps the old
value as if the user had chosen it. `graphics_options.SETTINGS_STEPS` / `settings_migration` / `migrate_settings`:
when the ini's `settings_version` is older than `SETTINGS_VERSION` (2), each step's keys are set once and the
version written; a later off stays. Run by run.py (`prepare`, logged "Settings: one-time update ...") and by the
launcher at start (after the Deck switch migration, before it reads the ini). A new ini starts at the current version
(launcher `INI_DEFAULTS`; run.py writes it into a missing file), so nothing is forced on a new install.

The list, from the released defaults (launcher `INI_DEFAULTS` and `PERF_DEFAULT_OFF` at v1.3.8, v2.0.0, v2.1.0,
v2.1.1, v2.2.0, v2.2.1, v2.3.0 and now; v1.4.0 is upstream's tag, not this fork's) and the cards:

| Key | Released default | Now | Evidence | Forced on once |
|---|---|---|---|---|
| `perf_particle_single_pass` | 0 in v2.0.0-v2.3.0 (`8d85929`, 2026-11-01) | 1 | single-particle-pass: T-H3b, Deck particle 1 (79.4 vs 77.1 FPS, 1,122 vs 1,316 draws); correct with the guard (particle fix 1 / 2); the user's decision 2026-11-13 | **yes** |
| `perf_particle_flip_guard` | none (a launcher Deck switch, off unless Deck Optimized; an unchecked one migrates as 0) | 1 | particle-flip-guard: Deck particle fix 1 / 2 (the user: torch animating, crypt floor fixed; "Yup, it's back" with it off); the user's PC test 2026-11-13 | **yes** |
| `stale_readback` | 0 in v1.3.8 and v2.0.0, 1 from v2.1.0 (`8600b28`) | 1 | the user: "we have specifically patched the issues that can arise from having this on". The fixes: readback-first-wait (a stale first readback fed UE4's sky light brightness: Hall of Heroes teal / white walls; verified by the user 2026-11-09, on by default), hzb-remap (stale HZB results culled Dan and the ground, T-HZ1; the remap serves the newest finished readback per primitive), W2 (the host-copy wait before watching pages; its removal in R1-stale-eop gave V2's black torch boxes). The user's ini and the Deck preset run it | **yes, step 2** |
| `fps_limit` | 0 in v1.3.8, -3 from v2.0.0 | -3 | a setting (frame cap), not a patch | no |
| every other `perf_*`, `present_*`, `display_vrr` | on from their first release (v2.0.0) | on | on all along: an off is the user's | no |

**Version 2, not 1:** version 1 had already run on the user's install when stale readbacks were added (their
medievil.ini got `settings_version=1` at 02:45 on 2026-11-13, after `2364371`), so a key added to step 1 would never
reach it. Step 2 holds only `stale_readback`; an ini at version 1 gets just that, an older one both steps.

Env-only fixes that became default since (`GOW3_READBACK_FIRST_WAIT`, `GOW3_POOL_ZERO_FOREIGN`) have no ini key and
already reach every install.

### 10.5 Prompt glyphs: the physical button or key a PS button is bound to

The user: every prompt shows the physical button the action is bound to, not the PS4 button's own icon (their
DualSense has Touchpad on Share / Create, so the restart prompt must show SHARE). Found: `ue4_glyphs.icons` already
did this for the Xbox and keyboard styles (the bound pad button's or key's icon, mouse binds with "Prefer mouse
binds"), but the PlayStation style always kept each PS button's own picture (Touchpad showed TOUCH). Fix built:
`icons('playstation')` maps each PS button to the game's own PS4 picture of the pad button it is bound to
(`PAD_PS4`: SDL back -> PS4_Share, a -> PS4_Cross, ...) where that is not its own picture (`OWN_PS4`). Both writers
use it, so the game's prompts and the menu agree: `overlay_prompts` (run.py, every start) copies the cache's
`prompts/<picture>.png` into `prompts/style/`, and `files` (the override pak) draws that texture into the atlas
cell, the small textures and the bone prompts. With the default binds only the touchpad differs: the game's atlas
cell and the menu's Touchpad prompt show SHARE (checked offline on the 01.00 paks: the atlas row's touchpad cell
is the game's SHARE art, every other cell unchanged). Before, the PlayStation style wrote no pak files at all.

The menu's Touchpad prompt is `prompts/style/Touchpad.png` (fallback the game's `PS4_Touch_Pad.png`); the prompt
and help name the button "Touchpad", as the launcher's Controls page does.

### 10.6 State

Fix built, not run. Build clean (no warnings in the last build), Python tests 206 run, OK (31 skipped),
graphics-settings-test PASS, pad-map-test PASS (built by hand). Tests: 9.6 (T-SM4-T-SM15,
updated for section 10, and T-SM16). Nothing launched. Commits: `3c42639` (binds-only input), `768ced0` (PlayStation
glyphs), `6ab5c19` (restart-only frame buffer, held restart), `2364371` (settings_version), `dc330e1` (arrows / Enter
fallbacks, the Load list on the binds), `fc4351d` (settings_version 2: stale readbacks).

### 10.7 First run (2026-11-13, run) and its fixes (fix built, not run)

The user's run of 9.6 on Windows at 4K (keyboard prompts, DualSense):

- **Run, as intended:** the layout (T-SM4, no half rows), arrows / Enter / Esc and Space (T-SM6), the held restart
  (T-SM7: empties when let go, restarts at 5 s, Square or Touchpad alone nothing), Frame buffer size (T-SM5), the
  flip guard on (T-SM10), the Load list, PlayStation glyphs (T-SM16). The DualSense works throughout. The mouse
  in the list did nothing on the first launch and worked on the second (nothing changed between them; not
  explained).
- **Found: the last row of most tabs hidden** (its help showed under the list). ImGui truncates the content height
  and the scroll to whole pixels (imgui.cpp CalcWindowContentSizes), so at the scroll's end the last row overhung
  the list by up to ~1.6 px (4K: 1.14 px) and the whole-row cut (0.5 px slack) dropped it. **Found too:** the
  scroll bar's InvisibleButton, placed at the scrolled top, stretched the scroll range past the content every
  frame (blank space, the list creeping). Confirmed offline (scratchpad `menu-scroll\harness.cpp`, real ImGui, the
  list's geometry at 2160 / 1440 / 1080 / 800 lines, 10-30 rows): as built the last row was hidden in 19 of 76
  layouts and the range too long in 57; with a 2 px slack (`CutSlack`) and the button's extent not counted, 0 and 0.
- **W/A/S/D:** the keyboard's left stick in play, so the menus ignored them while the game's own menus move with
  the stick. Now fallback directions like the arrows (a bind on the key wins); the Load list too.
- **Camera note:** "Turn off to disable behavior" (the user's wording) instead of "Untick a move".

Build clean; pad-map-test PASS (new W/A/S/D cases), graphics-settings-test PASS. To run: T-SM4 (every tab's last
row reachable, no blank space at the end, the Controls tab opens without creeping), T-SM6 (W/A/S/D move in the
menu and the Load list), T-SM8 (wheel, track click, thumb drag), T-SM9 (Deck Optimized, after the user's ini
backup).

**Second run (2026-11-13): 10.7's fixes verified** (last rows, the Controls tab, W/A/S/D, the scroll bar). **Found:**
wrapping up from the first row to the last left the list short of it on tabs with a scroll bar (up then down
showed it). The jump scrolled to the end measured before scrolling, and the list measures a few pixels longer once
scrolled (offline: 6 px at 25 rows, every display height; up to 17 rows exact). Fix built, not run: after the
last row is revealed the list stays at its end until the range settles (`MenuNav::pin_end`, TabBody); moving
the focus, the wheel or any drag ends it. Offline with the pin: the end reached in two frames in every layout.

**Wrap fix verified** (the user, 2026-11-13). **Load list: the settings menu's mouse (the user, 2026-11-13; fix built,
not run).** Moving over a save chooses it, a click chooses it, a double-click loads it; the wheel scrolls the list
(one save per notch) and the scroll bar drags or jumps (brighter under the mouse); SELECT / GO BACK / DETAILS
in the prompt bar are clickable (Gold under the mouse). The left button is the pointer's only (`list_mouse_buttons`,
as `menu_mouse_buttons`); a pad or key move still scrolls the chosen save into view, the mouse does not
(`choice_reveal`). DETAILS / SUMMARY moved from Square to Triangle (prompt picture `prompts/style/Triangle.png`,
fallback the game's `PS4_Triangle.png`; `StyleTriangle`), with a clickable DETAILS / SUMMARY button under Play time
(only when the save has a levels page). Title 66 -> 54 px and the content 20 px higher (ListTop 205 -> 185) to fit
it; the levels page shrinks its lines to stay above the button (a full save, ~22 levels, ran past the frame
before). The game behind dimmed 80% as under the settings menu; frame size and prompt bar unchanged.
To run: T-SM12 again (mouse: hover, double-click load, wheel, scroll bar, prompts, the button; Triangle on the pad
and its key; a left click no longer acts as Square).
**Load list mouse, Triangle and the DETAILS button verified** (the user, 2026-11-13: "everything looks like it works").
