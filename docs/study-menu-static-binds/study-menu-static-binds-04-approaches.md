Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 04

## 3. Approaches

### A. Rebind gameplay in `DefaultInput.ini` only (pak override)

- **Feasibility: low for face buttons; good as a helper.** `-ActionMappings` cannot remove the table's key,
  because the table adds it at run time. An ini line only adds a second key to an action. It works for:
  - the actions the table does not hold (Pause, ToggleForcedWalk, RecenterCamera on 01.02, the Movement\*
    D-pad; Movement\* also drives inventory navigation);
  - extra keys, such as a D-pad key for Jump, which the table's name map cannot hold.
- **Work:** about half a day: text edit, as `debug_menu_config` does for `PS4Game.ini`.
- **Risks:** the ini override loading is inferred, not seen for this file. Moving Movement\* also moves inventory
  navigation.
- **Breaks:** nothing by itself. Prompts do not follow ini-only keys: the prompt comes from the table row.
- **Test:** T-SB2 (section 5).

### C. Custom layout in the game's own tables (recommended)

- **How:**
  - The runtime pad map is physical (no `GOW3_PAD_MAP` for the standard 16 buttons).
  - The override pak carries edited `KeyRemapperTable_Classic.uexp` and `_Modern.uexp`. Gameplay rows get new
    keys and matching sprites; menu rows (`GUINext`, `GUIBack`, `GUISpecial`, both categories) and `SkipSequence`
    stay as shipped.
  - **C-c, the translation that keeps today's launcher meaning:** the launcher's pad column says "physical P acts
    as PS4 button X". For every gameplay row whose stock key is X, the new key is the FKey at P's position, and
    the sprite is P's. Both tables get the same permutation, so the game's Classic / Modern switch still works.
  - Extra sources that take no default away (Deck paddles, `misc1`, a second key on a button) stay in the
    runtime map: they add a button everywhere and never move a menu button.
- **Same-size edit:**
  - The FName index (int32) of `action.Key.KeyName` and the import index of `buttonPromptImage.ResourceObject`,
    per row.
  - The name map holds `Gamepad_FaceButton_Bottom/Left/Right/Top` (55-58), `LeftShoulder` 59, `LeftTrigger` 60,
    `RightShoulder` 62, `RightTrigger` 63, `Special_Left` 65 and `None` 111.
  - The imports hold `SP_PS4_Circle/Cross/L1/L2/R1/R2/Square/StickLeft/StickRight/Touchpad/Triangle` and
    `PS4_R1` (objects -17 to -28).
  - Both tables have the same row offsets: Interact key 0x024d / sprite 0x0438, Jump 0x07db / 0x09c6, Attack1
    0x0d6c / 0x0f57, Attack2 0x12fd / 0x14e8, Block 0x188c / 0x1a77, SwapWeapon 0x1e20 / 0x200b, Strafe 0x23b0 /
    0x259b, DanCam 0x2940 / 0x2b2b, TargetSwap 0x2ed4 / 0x30bf, OpenInventory 0x3f8d / 0x4178, SkipSequence
    0x4523 / 0x470e, ShoulderCharge 0x66ae / 0x6899.
  - D-pad, L3, R3 and Options keys need a name-map and import-map extension: a header rewrite, the package
    writer study-pc-settings-entry S1 / S7 already plans. The fallback is the row key `None` plus an ini
    mapping (A), but then the prompt has no matching sprite.
- **Options > Button Layout:** permute the `STR_GENERAL` text values among the button fields of each
  `ButtonLayoutDataTable` row. A permutation keeps the export's size: values are swapped and the tags' sizes swap
  with them. Every language follows, because the values are string-table keys.
- **Feasibility: high (found):** one code path, identical data in both builds, prompts table-driven. The pak
  mechanism is confirmed for same-size `.uexp` edits: T-PC1, the user: "it actually opened our options menu"; the
  edited `PauseMenu.uexp` loaded.
- **Work:**
  - Stage 1 experiment: half a day.
  - Gamepad C-c with the same-size subset (both tables, Button Layout labels, ini for Pause/L3/R3, launcher switch,
    run.py, glyph rules, tests): 2-3 days.
  - Name-map extension for D-pad, L3, R3 and Options keys: 3-5 days.
- **Risks:**
  - Two actions the game never shares on one button (for example Interact with GUINext on Cross) may both fire
    in one press. Inferred: UE4 fires every action bound to the key in the same input component. The launcher
    should warn on new overlaps; the Stage 1 experiment uses an overlap Classic already ships.
  - Restart-only: the table loads at start, as other pak features do.
  - The title screen before a save loads may run with the stock table. Inferred from the callers: the first
    `UpdateInputMap` is at save import.
- **What breaks / stays:**
  - **Prompts:** gameplay prompts follow; menu prompts are fixed and stay right; the Button Layout page needs
    the label permutation.
  - **Classic / Modern:** kept with C-c.
  - **Steam Deck:** works; Steam Input stays the physical layer.
  - **01.00 and 01.02:** one edit.
  - **Cheat codes:** physical buttons, the stock behaviour.
  - **The port's own menus:** with the pad identity they read physical buttons too.
- **Tests:**
  - Offline: every edit is found exactly once at its offset, nothing else changes, and both builds give the same
    result.
  - In game: T-SB1, then a full C-c run on 01.02, 01.00 and the Deck.

### B. Detect "in a menu" and swap the runtime's map

- **Signal candidates:**

  | Signal | What it covers | Gaps and costs |
  |---|---|---|
  | `SetGamePaused` / `IsGamePaused` wrappers | pause, inventory, store, item splash, lost souls unlock | title, options from the title, dialogs, confirmation pop-ups, map screen, books |
  | `SetInputMode_*` wrappers | title, options, pause (via Dan), pop-ups, lost soul dialog | the inventory; GameOnly is not called everywhere a menu closes (each pair must be checked) |
  | Game instance flags (`bPauseMenu` ...) | 6 flags | needs the game instance's address and property offsets from bytecode, as the camera hook does |
  | `PostEventAtLocationWithMotion` (the PC Settings wrapper) | menu sounds | activity only, not state |
  | Slate user focus | everything that focuses a widget | engine C++ internals per build; no hook exists |

  The existing hooks find natives by fixed per-build slot, name and prologue (`src/pc_settings_hook.h`,
  `probe.c install_pc_settings`). Four wrappers are about a day.
- **Transitions:** a button held across a switch changes meaning: Triangle held as Jump becomes GUISpecial in the
  inventory. The runtime needs `hold_after_capture`-style hiding (`runtime_pad.c:476-478`, `:587-590`) at every
  switch. Gameplay prompts (Interact) must keep the gameplay map, and menu-like gameplay screens (book, gargoyle
  dialogue, cutscene skip) need a decision each.
- **Feasibility:** medium. **Work:** 1-2 weeks, with launches over every menu type in both builds. **Risk:**
  high. A missed close leaves the menu map in gameplay (jump moves back), and a missed open leaves gameplay binds
  in a menu.
- **Breaks:** prompts would show the gameplay map in gameplay only if the glyph cells switched with it, which
  needs a runtime texture swap (study-glyphs option b). Classic / Modern unaffected. Deck the same.
- **Tests:** per menu (18 `DisableAllInputBelowPriority` users plus title and map), open and close with a held
  button, both builds.

### Others

| Option | Verdict |
|---|---|
| Hybrid "fixed accept/back only" in the runtime | Not possible without B's signal. Under C it is automatic: Slate accept and `GUIBack` stay physical. |
| A third layout in `KeyMapsEnum` | Needs enum and bytecode changes (`UpdateInputMap`'s select, the Button Layout page). Overwriting the two tables (C-c) is cheaper. |
| Runtime wrapper on `InputSettings::AddActionMapping` that rewrites the key | Any key and live changes become possible, but it must build a valid FKey (FName from the guest name pool, `KeyDetails` shared pointer). Prompts would still read the table. Keep it as a **trace only**: log the binds, which is cheap and useful for T-SB1. |
| Edit the loaded table rows in guest memory, then let the game re-apply them (Button Layout switch) | A later path to live rebinding from the port's menu; needs the DataTable's row map in memory. Not now. |
| Extra FKeys for keyboard-only binds through sceMouse buttons (7 keys) | Mouse buttons reach Slate too: a click the game received left the main menu deaf (mouse-input T-MS2). Rejected. |
