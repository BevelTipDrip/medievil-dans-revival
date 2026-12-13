Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 08

## 7. Follow-up (2026-11-13): keyboard-first, per-device independence kept

The user's goal, clarified:

- The feature is mainly for keyboard players.
- Each device keeps its own physical-to-PS4 map, as today. Gamepad defaults are logical, and a pad remap may
  keep moving the pad's menu buttons.
- The keyboard's menu keys stay the defaults while its gameplay keys are custom. Example: Space bound to Square
  must still accept in menus.
- The D-pad, L3, R3 and Options only need to stay bindable as today, through the port's pad layer. Game actions do
  not move onto them through the tables.

This changes the recommendation in sections 3-5: a static table shared by both devices (C) breaks per-device
independence. The candidates are a table switched by device in use (7.1) and additive keyboard keys (7.2).

### 7.1 Per-device tables, switched at run time

**Model:**

- The pad keeps today's runtime map (`GOW3_PAD_MAP`) and the game's own table, stock Classic or Modern.
- The keyboard layer becomes static: the default keys (`runtime_pad.c:169-176`) always send their default PS4
  button, so menus see the default keys. Keys bound to the D-pad, L3, R3 and Options keep working as today:
  global, menus follow them.
- While the keyboard is the device in use, the runtime has the game apply a *keyboard table*: the current table's
  rows with the keyboard's gameplay keys.
- Derivation: for a row whose stock key is PS4 button X, the launcher's keyboard column binds key K(X). The row's
  new key is D(K(X)), the PS4 button that key K(X) sends by default; the row's sprite is that button's.
  Example: Space bound to Square makes Attack1's row (Modern: Square) take Cross; Space sends Cross, which
  accepts in menus and attacks in gameplay.
- Rows not edited: `GUINext`, `GUIBack`, `GUISpecial`, both category rows and `SkipSequence` (7.3).
- Because the derivation uses the current table's stock keys, Classic and Modern both work.

**New keys (not one of the 16 defaults, e.g. G) and mouse buttons:**

- A mouse button bound to the same PS4 button as a key sends that key's default button. No extra slot is needed.
- A new key needs a *free slot*: a table button (Cross, Circle, Square, Triangle, L1, R1, L2, R2, touchpad) whose
  default key the custom keyboard map no longer uses. The new key sends that button statically, so it also has
  that button's menu meaning. The freed default key still sends it too: in gameplay it does the new key's action.
- Counting: the launcher gives each PS4 button one key, so the unused default keys are at least as many as the
  new keys. They can still run out among *table* buttons when default keys of table buttons are rebound to the
  D-pad, L3, R3 or Options. The launcher must refuse that case with a message.
- Prefer Square as a free slot: it has no menu meaning apart from cheat codes.

**Can the runtime switch the applied table? Yes, inferred feasible, through the game's own path.** The game
already re-applies a table mid-session: Options > Button Layout calls `SetControlConfig` → `UpdateInputMap` (2.2).
The runtime would edit the active table's rows in memory, have the game run `UpdateInputMap`, and then restore the
stock rows. `SetInputActionsMap` keeps *copies* of the rows in `InputActionMap`, so the restore does not undo the
binds. Later unbinds use those copies, so they stay correct. Pieces:

| Piece | How, both builds | State |
|---|---|---|
| Game instance, `InputSettings`, the class | Wrap `InputSettings::AddActionMapping` (slots 2.6). A call whose `Stack.Node` (FFrame +0x10) is `BindActionRemapper` (in-memory script size 0x2a4, identical in both builds) gives the game instance (`Stack.Object` +0x18) and `InputSettings` (Context). The class is the function's Outer (+0x20). | found: offsets are the port's working hooks (`probe.c:722`, `:880-896`, `pc_settings_hook.h`) |
| `UpdateInputMap` UFunction | The class's function children: the one with script size 0xa0 and the known bytes. UStruct `Children` (+0x38) and UField `Next` (+0x28) are the 4.21 layout. Alternatively, `SetControlConfig`'s script holds the pointer at mem 0x007d. | `Children` / `Next` offsets inferred; the rest found |
| The two table objects | `UpdateInputMap`'s script: `EX_ObjectConst` pointers at mem 0x000b (Modern) and 0x001e (Classic) | found (kis3 token dump) |
| Rows | `UDataTable::RowMap` (inferred +0x30, after `RowStruct` +0x28) maps FName to row memory. The field offsets come at run time from `RowStruct`'s property chain (`Offset_Internal` +0x44): `action` → `Key.KeyName` (FKey: FName, then a `KeyDetails` shared pointer) and `buttonPromptImage.ResourceObject`. | inferred; check in X1 |
| Calling `UpdateInputMap` | `UObject::ProcessEvent(function, NULL)` through the game instance's vtable. **The slot is not found yet:** a quick byte heuristic gave a wrong candidate. Find it offline in Ghidra from a BlueprintImplementableEvent thunk; it is expected to be the same in both builds (same engine). The port already calls guest virtual functions on the game thread from `scePadReadState` (`runtime_extra.c` `ue4_set_cvar`, vtable +0x20 / +0x68). | to find |
| Where to apply | In `scePadReadState` (the game thread, the same place as the live cvars), before that read's state is returned. The press that switched devices then already acts under the new table, with no wrong frame. | inferred |

**Rejected alternative:** calling `AddActionMapping` / `RemoveActionMapping` (or their C++ functions) directly and
editing `InputSettings.ActionMappings`. It skips the game's `InputActionMap` (prompts, later unbinds) and its
`InputMappingsChanged` event. Dan caches the Interact keys on that event (`ProcessInputMappingChanged`, used to
resolve shared buttons), so the cache would go stale.

**Safety mid-gameplay:**

- **Held buttons.** UE4's keymap rebuild (`ForceRebuildKeymaps`, run by `AddActionMapping(…, true)`) leaves key
  states alone (inferred). A table button held across a re-apply would release into a different action: Block
  pressed, then released as something else, so Block never ends. Rule: switch only on a *press edge* of a table
  button from the other device, and only when the current device holds no table button.
- **Re-entrancy.** `UpdateInputMap` runs about 19 unbinds, 19 binds and 19 keymap rebuilds. Running it inside
  the input poll is ordinary game-thread work (inferred). It must never run from inside a game call of the same
  path. The `AddActionMapping` wrapper knows when the game is applying.
- **The game's own re-applies** (save load, Options > Button Layout, the inverted-camera option) apply stock rows.
  The wrapper sees `BindActionRemapper` calls the runtime did not start. On the next pad read, while the keyboard
  is the device in use, the runtime applies the keyboard table again.
- **Rows' `KeyDetails`.** The rows are cooked FKeys; their shared pointers are probably empty until looked up
  (inferred). Copy only the FName while they are empty. Otherwise swap whole FKeys (a permutation, reference
  counts unchanged), or refuse with a log line.
- **No save change.** `CurrentKeyMap` is never touched; the save keeps the player's Classic / Modern choice.
- **Steam Deck:** a pad alone never switches, so behaviour is today's.

**Prompts:**

- `GetButtonIconForAction` reads `InputActionMap`, so prompts made after a switch show the new row's sprite.
- Property-bound brushes repaint live, for example `PlayerHUD`'s `Get_SwapButton_Brush_0`.
- Prompts already on screen (a tutorial prompt, a button bar) keep their picture until rebuilt (inferred).
- The atlas cells are written at start for one style (study-glyphs.md). With the Keyboard style, cell X should
  draw the key whose gameplay action sits on X: the default key, or the new key on a free slot. The menus then
  show the default menu keys too. A per-device live glyph switch is study-glyphs option (b), separate.

**Debounce and both devices at once:**

- Only button presses switch; sticks, WASD and mouse motion never do, since movement does not depend on the table.
- Optionally, a minimum of 250 ms between switches.
- While one device holds a table button, the other device's presses act under the current table and do not
  switch. Example: pad Cross during keyboard play does what the keyboard table put on Cross. Log it once.

**Size:**

- Offline: ProcessEvent slot, `RowMap` / `Children` offsets, both builds. 1-2 days.
- Runtime: finder, row edit / apply / restore, device tracking, hold rules, log lines, C tests for the byte
  checks. 3-4 days.
- Launcher: keyboard column semantics, free-slot assignment and refusals, glyph cells. About 2 days.
- Launches: X1-X3 below, a full run on 01.02 and one on 01.00.
- Total about 1.5-2 weeks.

**Risks:** the ProcessEvent slot and the UDataTable layout are not seen yet; brush copies (a cached
`ResourceHandle` in a row brush, inferred unused); stale prompts already on screen; a re-apply during a level load;
the title screen before the first table apply (the save import); the device rule when both devices are held.

**Cheap first experiments:**

| # | Change | Proves | Launch |
|---|---|---|---|
| X1 | Log-only wrapper on `AddActionMapping`. Logs per apply: count, calling function (script size), game instance, `InputSettings`, the two table pointers read from `UpdateInputMap`, each table's row count (19 expected if the `RowMap` offset is right), and the `KeyName` / `ResourceObject` offsets from `RowStruct`. The user loads a save and toggles Options > Button Layout twice. | every object is found in this build; no behaviour change | yes, once per build |
| X2 | At the first apply, the runtime swaps Jump and Attack1 in the Modern table's rows in memory (as T-SB1, but in memory). The game's own Button Layout toggle applies it. | an in-memory row edit drives gameplay and prompts, menus unchanged, without calling the game | yes |
| X3 | With the ProcessEvent slot found: a test key makes the runtime call `UpdateInputMap` mid-gameplay with and without the X2 edit | runtime re-apply; held-button rules | yes |

T-SB1 (the pak edit, section 5) stays the cheapest proof that the table alone drives gameplay while menus keep
their buttons. It needs no runtime code.

### 7.2 Additive keyboard keys (static, no switching)

- **Mechanism:** the launcher lets a PS4 button take extra keys or mouse buttons; the runtime already supports
  several sources per button (`ButtonMap`, `runtime_pad.c:157-158`). `apply_button_map` replaces a button's
  sources, so it needs an "add" form such as `cross+=K`. Default keys never change, so menus keep the defaults.
- **Cost:** an extra key has its button's menu meaning: K → Cross also accepts.
- **What it covers:**
  - more keys and mouse buttons for a button (mouse left as Square, Attack in Modern);
  - moving keys between buttons that have no menu meaning (Square; L3 / R3 / Options / D-pad stay global anyway).
- **What it does not cover:**
  - re-purposing a default key: Space as Square while Space still accepts, which is the user's own example;
  - freeing a default key from gameplay.
- **Size:** 1 day (launcher column, runtime syntax, glyph cells showing the extra key), no game-side work.
- **Verdict:** a useful near-term step, but not the user's goal on its own.

The menu meaning of each PS4 button (found, 2.4): Cross accept / GUINext; Circle back; Triangle GUISpecial
(inventory, bestiary); L1 / R1 categories; L2 / R2 subtabs; touchpad closes the inventory; Options pause and back;
D-pad navigation. Square has none (cheat codes only).

### 7.3 Cutscene skip (plan only, no decision)

**How skipping works today (found, 01.02 disassembly):**

| Cutscene type | Input | Details |
|---|---|---|
| In-engine sequences (`Blueprints/Sequences/BP_Sequence_Control`, placed in about 40 cutscenes: Hall of Heroes intros and rewards, boss intros and outros, Dan's intro, boulders, Ant Caves fairies) | **Action 8 `GUIBack`**, listener at priority 8 (Sequence); `RegisterInputEventHandlers` first blocks everything below 8 | `OnGUIBackPressed` (ubergraph entry 0x19ce): on `Level_IN_MM` (title) it runs `HandleMainMenuSequence` (jump to the menu frame); elsewhere (0x1106 → 0x05e5) `if IsSkippable: SkipSequence()` (set the playback position to the end), then a **0.5 s `RetriggerableDelay` debounce** (`DelayInput`). No hold timer. Not skippable: nothing happens (the "not skippable" message is a stripped `PrintString`). |
| Its prompt | **`SkipSequence` row (action 28)** | When `IsSkippable`, a `ButtonBar` with `IncludeSkipButton` calls `AddButtonPromptForAction(PROMPT_SKIP, 28)`: the picture comes from the `SkipSequence` row, Circle in both layouts. No listener on action 28 was found in the decoded assets: the row is the prompt only, and the button is `GUIBack`. Both are Circle, so they agree today. |
| FMV cinematics (`UI/Movies/UI_VideoPlayer`, used by `Level_AV_00` and `Level_AV_GameIntro`) and intro text (`UI/IntroScrollingText`) | **Raw `IsInputKeyDown(Gamepad_FaceButton_Right)`** (`ProcessInput` → `Circle Button`) | The callers in the two levels' scripts, which also bind `GUIBack` / `GUINext` action events, were not decoded (hold or press not known). The intro text has a 1 s `Delay` around skipping. |
| Return from the background | none | Dan skips the active sequence after a suspend (`IsRecentBackground`, 0x4ed7). Not input. |

**Options for keeping it fixed:**

1. **Fixed on Circle, as a menu button (no work).** Skip is `GUIBack` plus raw Circle, both menu-side and
   untouched by 7.1 / 7.2. Keep the `SkipSequence` row stock in the keyboard table so the prompt matches. Keyboard:
   the default Circle key (Left Shift) skips; with the Keyboard prompt style the prompt shows it.
2. **Follows gameplay.** Make `BP_Sequence_Control` listen to action 28 instead of 8: one same-size byte, the
   `EX_ByteConst` 8 in `RegisterInputEventHandlers` (mem 0x00bb call; offset to take in both builds). The
   `SkipSequence` row then decides both the button and the prompt, and the keyboard table may move it. FMV and
   intro text stay raw Circle unless their key names are edited (a name-map change). Skipping would then differ
   between cutscene types.
3. **Both.** Keep `GUIBack` and add 28. That is not same-size (a second register call); alternatively, give the
   `SkipSequence` row an extra ini key. It costs more for little gain.

Option 1 matches the "menus keep the defaults" goal; 2 and 3 are only worth it if players expect the gameplay
"back" or "attack" key to skip.

### 7.4 Summary of the follow-up

Superseded by section 10, after the user's preferred idea (native keyboard input, section 8) and the truth table
(section 9). Kept for 7.1-7.3: per-device tables remain the fallback, additive keys the quick option, and the
skip plan stands.
