Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 03

## 2. How the game reads input (findings)

### 2.1 `OVERBITE/Config/DefaultInput.ini` (pakchunk0, both builds; found)

- Face-button gameplay and GUI actions are present with **`Key=None`**: `Attack1`, `Attack2`, `Block`, `DanCam`,
  `GUIBack`, `GUINext`, `GUINextCategory`, `GUIPreviousCategory`, `GUISpecial`, `Interact`, `Jump`,
  `OpenInventory`, `ShoulderCharge`, `SkipSequence`, `Strafe`, `SwapWeapon` and `TargetSwap`.
- Fixed in the ini:
  - `GUIUp/Down/Left/Right`: D-pad and arrows.
  - `MovementUp/Down/Left/Right`: D-pad and WASD.
  - `GUINextSubTab`: R2 and E; `GUIPreviousSubTab`: L2 and Q.
  - `Pause`: `Gamepad_Special_Right` (Options); `ToggleForcedWalk`: L3.
  - Debug simulation speed: Add / Subtract.
  - 01.02 only: `RecenterCamera` on R3. This is the only difference between the builds.
- Axes: `MoveForward/MoveRight` (left stick, WASD, arrows), `TurnRate` (right stick X), `LookUpRate` (right
  stick Y).
- An override of this file in the pak is expected to load like the `PS4Engine.ini` and `PS4Game.ini` overrides
  the port already ships. Inferred: it is the same config hierarchy. It has not been tested for this file. The
  4ba06ad attempt (debug-menu-0102 card) did not show whether the edit loaded, because R3 was blocked by Blueprint
  logic.

### 2.2 The layout tables and the remapper (found)

`OVERBITE/Content/Blueprints/KeyRemapping/`:

- `KeyMapsEnum`: Classic 0, Modern 1.
- `KeyRemapperStruct`: per row `actionName` (string), `action` (`InputActionKeyMapping` with an FKey), `axis`,
  `buttonPromptImage` (SlateBrush), `ActionID` (`InputActionEnum`) and `AxisID`.
- `KeyRemapperTable_Classic` / `_Modern`: `.uexp` 27,172 bytes each, the same md5 in both builds (Classic
  `36e528d7...`, Modern `4d6b24df...`; the `.uasset` files are identical too).

| Row (ActionID) | Classic key | Modern key | Kind |
|---|---|---|---|
| Interact (19) | R1 | Triangle | gameplay |
| Jump (20) | Circle | Cross | gameplay |
| Attack1 (1) | Cross | Square | gameplay |
| Attack2 (2) | Square | Circle | gameplay |
| Block (3) | Triangle | R1 | gameplay |
| SwapWeapon (31) | R1 | Triangle | gameplay |
| Strafe (29) | R2 | R2 | gameplay |
| DanCam (4) | L2 | L2 | gameplay |
| TargetSwap (30) | L1 | L1 | gameplay |
| ShoulderCharge / Daring Dash (27) | Triangle (`PS4_Triangle` bone prompt) | R1 (`PS4_R1`) | gameplay |
| OpenInventory (25) | touchpad | touchpad | gameplay, also closes the inventory |
| SkipSequence (28) | Circle | Circle | cutscene skip (menu-like) |
| GUINext (11) | Cross | Cross | menu |
| GUIBack (8) | Circle | Circle | menu |
| GUINextCategory (12) / GUIPreviousCategory (14) | R1 / L1 | R1 / L1 | menu |
| GUISpecial (17) | Triangle | Triangle | menu |
| LookUpRate, MoveForward | right / left stick (axis rows) | same | axes |

`InputActionEnum` values were read from the enum's names and display map. They match the IDs the menus pass to
`RegisterButtonDownEvent`: 8 GUIBack, 11 GUINext, 26 Pause.

**The remapper** (`Blueprints/GameInstance/OverbiteGameInstance`, export numbers the same in both builds; the
bytecode is identical apart from debug strings):

- `UpdateInputMap` (export 304) picks Classic or Modern by `CurrentKeyMap` (saved in the game state) and calls
  `SetInputMapFromDataTable` (export 280).
- `SetInputMapFromDataTable` loops over the table's rows and builds `ActionID -> row` (`Map_Add`, so one row per
  action). Its Cross/Circle swap block runs only if `GetCrossCircleButtonSwapped()` (the port answers no). It then
  calls `SetInputActionsMap` (export 278).
- `SetInputActionsMap` calls `UnbindActionRemapper` (export 282) for every old row, then `BindActionRemapper`
  (export 284) for every new row. It then stores the map in `InputActionMap` and fires `InputMappingsChanged`.
- `BindActionRemapper` sets `action.ActionName = Conv_StringToName(actionName)`, then calls
  `GetInputSettings().AddActionMapping(action, true)`. `Unbind` does the same with `RemoveActionMapping`.
- Callers of `UpdateInputMap` in the assets checked:
  - `ImportGameStateFromSaveGameObject` (export 111, mem 0x02d4);
  - `SetControlsInverted` (192, 0x007a);
  - `SetControlConfig` (306, 0x007c). Options > Button Layout calls this.
- Inferred, UE 4.21 source: `RemoveActionMapping` removes only an equal mapping (same name, key and modifiers),
  and `AddActionMapping` is `AddUnique` plus a keymap rebuild. So an extra ini mapping for `Jump` survives a
  layout switch, and an edited row key is removed again on the next switch.

### 2.3 Action dispatch and menu priorities (found)

- `Blueprints/InputManager/BP_InputDelegateActor` binds every action by name except `DebugSwapShield` (`InpActEvt_<Action>`: 32 actions on 01.02, 31 on 01.00)
  and the four axes. It forwards them as `ProcessInputActionPressed/Released(ActionID, Key)` (game instance export
  216). That function walks a priority-sorted listener list for the action, calls each listener's delegate, and
  stops after one that consumes.
- `InputPriorities`: Player 1, CrystalCapture 2, Statue 3, Interactive 4, LostSoul 5, Inventory 6, Bestiary 7,
  Sequence 8, PauseMenu 9, SOptionsPanel 10, SButtonLayoutPanel 11, SBrightnessPanel 12, SColorblindSettingsPanel
  13, MapScreen 14, ConfirmationPopUp 15, DemoThankYou 16, PSNPurchaseUI 17, DebugMenu 18.
- When a menu opens it calls `DisableAllInputBelowPriority` (`OverbiteGameInstanceFunctions` export 367). That
  calls the game instance's `BlockAllInputBelowPriority` (export 328), which calls `BlockAllButtonDownEvents`,
  `BlockAllAxisEvents` and optionally `BlockAllButtonUpEvents` at the menu's priority. 18 assets call it.
- Game-instance menu flags (bool properties): `bPauseMenu`, `bInventoryMenu`, `bBestiaryMenu`, `bStoreMenu`,
  `bBookUI`, `bDialogueInteract` (`Get/SetPauseMenuVisible` etc. in `OverbiteGameInstanceFunctions`).

### 2.4 How each menu reads input (found, 01.02 disassembly; the same assets exist in 01.00)

| Screen | Select / accept | Back | Navigation / other | Raw key reads (`IsInputKeyDown`) |
|---|---|---|---|---|
| Pause menu | UMG button `OnClicked` (Slate focus, `SetUserFocus`) | actions 8 GUIBack, 26 Pause | Slate focus | none (cheat codes: `BP_TrophyManager.CheckCheatCode`, fed by the pause menu) |
| Options (`WidgetOptionsMenu/Base`) | `OnClicked`; `SetInputMode_GameAndUIEx(SFXSlider)` | 8, 26 | Slate focus | none |
| Button Layout page | 11 GUINext (switch layout) | (manager) | - | none |
| Inventory (`InventoryMenu`) | 11 GUINext, 17 GUISpecial | 8; 25 OpenInventory closes | 12-15 categories / subtabs, 21-24 **Movement\*** (D-pad), axes 3/4 | Triangle, L1, R1, L2, R2 |
| Bestiary | `OnClicked` (`BestiaryUIButton`); prompt 11 | 8 | 12-15, 17 | D-pad, left stick up/down, Circle, Triangle, L1, R1, L2, R2 |
| Map screen (`MapPawn`) | 11 GUINext | | 17, axes 3/4, `SetInputMode_GameOnly` | none |
| Title (`MainMenu`, `MainMenuPawn`) | `OnClicked`; `SetInputMode_UIOnlyEx` / `GameAndUIEx` | | | none |
| Confirmation pop-ups, lost soul dialog, lost souls unlock, demo thank-you | `OnClicked`; `SetInputMode_GameAndUIEx` | the Acknowledge / Small pop-ups register actions (IDs not decoded) | | none |
| New item splash | | | `SetGamePaused` | Cross, Circle |
| Cutscenes (`BP_Sequence_Control`), intro text, video player | | 8 GUIBack; raw Circle | `ButtonBar` prompt for 28 SkipSequence | Circle |
| Dan in gameplay | actions through the dispatcher (19, 25, 26, 27, 30, 31, 33, 22/23, 8 = closes the pause menu, `GUIPreviousSubTab` leads to the 01.02 DanCam toggle check, purpose inferred) | | | none |

- Raw gamepad **key events** exist only for debug features: Dan's R3 debug menu, 01.02's L1 + R1 combo flags, and
  the main menu pawn's R3. Keyboard key events (NumPad, R, Five, Tab, brackets) are developer leftovers that never
  fire on a PS4 build.
- Dan reads the Interact keys back from `InputSettings.GetActionMappingByName(Interact)` (export 314
  `ProcessInputMappingChanged`), to resolve a button shared by two actions. It therefore follows the table.
- Inferred, UE 4.21: UMG `OnClicked` fires from Slate's accept key, which is the platform's gamepad accept
  (Cross unless the PS4 "enter button" says Circle), Enter or Space. It is not an action mapping, so no table or
  ini edit moves it.

### 2.5 Prompts (found)

- Every action prompt is `AddButtonPromptForAction(ActionID)` or `GetButtonIconForAction(ActionID)`, which read
  `InputActionMap[ActionID].buttonPromptImage`: the active table row.
  - Menus: 11 / 8 (pause, inventory, bestiary, lost soul dialog, Button Layout).
  - Gameplay: Interact 19 (`InteractButton`), SwapWeapon 31 (`PlayerHUD` swap icon), `BP_TutorialPrompt`,
    `ButtonBar` skip 28, `ItemWidget`.
- Options > Button Layout labels each controller button from `UI/OptionsMenu/ButtonLayoutDataTable` (rows Classic
  and Modern; per button a `STR_GENERAL` key such as `PMENU_OPTIONS_ACTION_JUMP`). The file is the same in both
  builds. With a custom layout these labels are wrong unless that table is edited too.

### 2.6 Natives for a menu signal (found, `natives.py` on both eboots; slot = `FNameNativePtrPair` exec slot)

| Native | 01.00 slot / exec | 01.02 slot / exec |
|---|---|---|
| `GameplayStatics::SetGamePaused` | 0x519fa48 / 0x2910980 | 0x519ffc8 / 0x2913740 (same as study-pc-settings-entry 1.4) |
| `GameplayStatics::IsGamePaused` | 0x519f8e8 / 0x290e1c0 | 0x519fe68 / 0x2910f80 |
| `WidgetBlueprintLibrary::SetInputMode_GameOnly` | 0x5012548 / 0x1a70240 | 0x5012ac8 / 0x1a72ec0 |
| `...SetInputMode_GameAndUIEx` | 0x5012538 / 0x1a700a0 | 0x5012ab8 / 0x1a72d20 |
| `...SetInputMode_UIOnlyEx` | 0x5012568 / 0x1a70400 | 0x5012ae8 / 0x1a73080 |
| `InputSettings::AddActionMapping` | 0x51baba8 / 0x292ac50 | 0x51bb128 / 0x292da10 |
| `InputSettings::RemoveActionMapping` | 0x51bac28 / 0x292b340 | 0x51bb1a8 / 0x292e100 |
| `InputSettings::GetActionMappingByName` | 0x51babd8 / 0x292af90 | 0x51bb158 / 0x292dd50 |

Callers (found): `SetGamePaused` is called by the pause menu, `Inventory`, `InventoryMenu`, `LostSoulsUnlock`,
`NewItemPickupSplash`, `Store`, Dan, and the Hall of Heroes exit trigger. `SetInputMode_GameOnly` is called by
Dan, the confirmation pop-ups, `MainMenuPawn`, `MapPawn` and `NewItemPickupSplash`. The **pause menu and the
inventory never call `SetInputMode`**: Dan sets GameAndUI for pause. No keyboard library is among the imports the
port resolves (`src/import_names.inc`: sceMouse yes, sceKeyboard / sceImeKeyboard no).
