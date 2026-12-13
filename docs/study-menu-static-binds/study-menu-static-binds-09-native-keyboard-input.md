Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 09

## 8. Native keyboard input (the user's preferred idea)

The idea: keyboard keys stop becoming PS4 pad buttons. The runtime sends the engine real key events (SpaceBar, W,
Escape ...), as on a PC, and keyboard binds become UE4 key mappings. The missing PS4 keyboard library only means
the PS4 driver is absent. The engine's input layer above it (Slate, `UPlayerInput`) is platform-neutral.

### 8.1 What the build has (found, both eboots)

- **The keyboard FKeys exist.** The `EKeys` static initializer builds `FKey` objects from ASCII names
  (`lea rdi, <static FKey>; lea rsi, "<name>"; call`). The UTF-16 display names, such as "Space Bar", are there
  too (`EKeys::Initialize`).

  | Static `FKey` | 01.00 | 01.02 |
  |---|---|---|
  | `EKeys::Enter` | 0x5b1b1f0 (name "Enter" 0x3cbd1c4, init 0xb64c78) | 0x5b1b230 (0x3cc0824, 0xb678f8) |
  | `EKeys::SpaceBar` | 0x5b1b250 (0x3cbd1e0, 0xb64d40) | 0x5b1b290 (0x3cc0840, 0xb679c0) |
  | `EKeys::LeftMouseButton` | 0x5b1b148 (0x3cbd160, 0xb64b1a) | 0x5b1b188 (0x3cc07c0, 0xb6779a) |
  | `EKeys::Gamepad_FaceButton_Bottom` | 0x5b1bdd8 (0x3cbd59e, 0xb66555) | 0x5b1be18 (0x3cc0bfe, 0xb691d5) |

  The statics follow `EKeys` declaration order at a 0x18 (`sizeof(FKey)`) stride. For example, Enter → SpaceBar
  is 0x60, four keys: Enter, Pause, CapsLock, Escape. A runtime can read any key's FName from its static after
  start.
- **No `Virtual_Accept` / `Virtual_Back` keys** (no such strings in either eboot). Inferred: this build's Slate
  takes Enter, SpaceBar and `Gamepad_FaceButton_Bottom` as a button's accept key directly (the 4.21 `SButton`), and
  its default navigation uses the arrows and Tab for keys, the D-pad and left stick for pads.
- **The message handler's vtable** is known from the mouse code (study-mouse-input.md 2.3):
  - Found: `OnMouseDown` +0x30, `OnMouseUp` +0x40, `OnMouseDoubleClick` +0x50, `OnMouseWheel` +0x60,
    `OnRawMouseMove` +0x78.
  - Inferred from the 4.21 order (`FGenericApplicationMessageHandler`), which fits those five: `OnKeyChar` +0x18,
    `OnKeyDown` +0x20, `OnKeyUp` +0x28.
  - The PS4 input code reaches the handler through a shared reference, e.g. 01.02 0xb75c5c
    `mov rdi,[rbx]; mov rax,[rdi]; call [rax+0x40]`. The owning object and its offset are **to read offline**
    from that function (it starts near 0xb74d20 in 01.02).
- **Raw-check natives** (found, `natives.py`):

  | Native | 01.00 slot / exec | 01.02 slot / exec |
  |---|---|---|
  | `PlayerController::IsInputKeyDown` | 0x526aed8 / 0x2a41e70 | 0x526b458 / 0x2a44c30 |
  | `PlayerController::WasInputKeyJustPressed` | 0x526b1a8 / 0x2a446e0 | 0x526b728 / 0x2a474a0 |
  | `PlayerController::GetInputKeyTimeDown` | 0x526ae58 / 0x2a41580 | 0x526b3d8 / 0x2a44340 |

### 8.2 The injection point

Two routes, both on the game thread at `scePadReadState`, which is the same place as the live cvars:

- **Through the handler:** `MessageHandler->OnKeyDown(keyCode, charCode, isRepeat)` (+0x20) and `OnKeyUp`
  (+0x28). These are the calls a PC platform layer makes. `FSlateApplication::OnKeyDown` turns the codes into an
  FKey through `FInputKeyManager`, whose tables come from the platform (`FPlatformInput::GetKeyMap` /
  `GetCharKeyMap`).
  - **Unknown: whether the PS4 platform fills those tables.** If it does not, every key becomes `EKeys::Invalid`
    and is dropped. `OnKeyDown`'s return value (handled or not) shows this in the first log line.
- **Past the code mapping:** `FSlateApplication::ProcessKeyDownEvent(const FKeyEvent&)` / `ProcessKeyUpEvent`,
  with an `FKeyEvent` whose FKey is copied from the `EKeys` static. It needs the function addresses and
  `FKeyEvent`'s layout and vtable. All three can be read offline from `FSlateApplication::OnKeyDown`, which builds
  one.

The Slate route covers menus and gameplay, as on a PC:

- Slate first offers the key to the focused widget: UMG accept and navigation.
- Unhandled keys go to the game viewport, then `UGameViewportClient::InputKey`, the player controller and
  `UPlayerInput`, which applies the action and axis mappings.
- Inferred: user index 0 becomes controller 0, the same local player as the pad. Keyboard and pad then merge in
  one `UPlayerInput`, as on a PC: both at once work with no switching.

Not taken: `APlayerController::InputKey` / `UPlayerInput::InputKey` directly. That is gameplay only; UMG accept
and navigation would not see the keys.

### 8.3 Gameplay through `DefaultInput.ini` keyboard mappings

- The table adds only pad keys, and `RemoveActionMapping` removes only exact matches (2.2). Lines such as
  `+ActionMappings=(ActionName="Jump",Key=SpaceBar)` added to the override pak's `DefaultInput.ini` therefore stay
  bound next to the table's pad key (inferred; T-SB2 tests the same rule with L3).
- Axes already list keys: `MoveForward` W/S/Up/Down, `MoveRight` A/D, `TurnRate` Left/Right (found). They work as
  soon as keys arrive. `LookUpRate` has no key; add one, for example PageUp/PageDown. Mouse look stays on the
  sceMouse path.
- Classic / Modern changes only the pad keys. Keyboard binds are per action, so they are independent of the
  in-game layout and of the pad. This is the per-device independence the user wants, with no switching.
- Dan's shared-button logic reads every key of `Interact` from `InputSettings` (`ProcessInputMappingChanged`), so it
  includes the keyboard keys.
- **Template leftovers in the stock ini that would go live and must be removed in the override:**
  - `MovementUp/Down/Left/Right` on W/A/S/D. Dan listens to `MovementLeft/Right` (actions 22/23) in gameplay, and
    the inventory navigates with `Movement*`, so give them non-WASD keys.
  - `GUIUp/Down/Left/Right` on the arrows; keep these for menus, but they share keys with `TurnRate`.
  - `GUINextSubTab` E, `GUIPreviousSubTab` Q.
  - `DebugIncrease/DecreaseSimulationSpeed` on Add / Subtract.
  - Also `bF11TogglesFullscreen`, `bAltEnterTogglesFullscreen`, and the console key Tilde (no console in a
    shipping build, inferred).
- **Developer key events in Blueprints would fire too** (found, 2.4). Each needs neutralizing before its key can
  be injected: a same-size edit of the key's FName in the class's `InputKeyDelegateBinding`, or the runtime never
  injects it.

  | Asset | Key | What it does |
  |---|---|---|
  | `UI/Map/MapPawn` | **G** | `SetLevelCompleted(ActiveLocation.Level, true)`: **marks the selected level completed in the save** (no guard seen) |
  | `UI/Map/MapPawn` | C, A, U | not decoded |
  | `BP_df_character` (Dan) | R | `RemoveHealth(30)`, guarded by `IsPackagedForDistribution()` (no-op in this build) |
  | `BP_df_character` | Five, NumPad 2/4/6/7/8/9 | debug: item effect, camera |
  | `BP_HH_Manager` | Y | guarded |
  | `BP_CameraManager` | Tab, [, ] | fades |
  | `WaterBody_BP0` | E | water plugin |
  | `GlobalUpdater_BP` | AnyKey | fires for pad keys too today |

### 8.4 Menus

| Menu input | Native keyboard | Notes |
|---|---|---|
| UMG accept (pause, options, title, pop-ups, dialogs) | Enter / Space on the focused button (inferred, 4.21 Slate) | no ini needed |
| UMG navigation | arrows, Tab / Shift+Tab (inferred) | |
| `GUIBack` (back everywhere, cutscene skip) | needs an ini key, e.g. Escape | Escape on both `Pause` and `GUIBack` could close and reopen pause in one press (both fire); test before binding both |
| `GUINext` (inventory, map screen, Button Layout) | ini key, e.g. Enter | Space too if wanted |
| Categories / subtabs / `GUISpecial` / `Movement*` (inventory) | ini keys chosen for menus (e.g. PageUp/PageDown, Q/E, a free key; `Movement*` on IJKL) | |
| **Raw pad checks** (`IsInputKeyDown(Gamepad_*)`): item splash (Cross, Circle), FMV and intro text (Circle), inventory (Triangle, L1, R1, L2, R2), bestiary (D-pad, left stick up/down, Circle, Triangle, L1, R1, L2, R2) | **miss the keyboard** | fallback below |

Fallbacks for the raw checks:

- **(a) Wrap `IsInputKeyDown`** (slots above), recommended. When the asked key is one of those pad keys and its
  keyboard menu key is held (Escape for Circle, Enter for Cross, arrows for the D-pad ...), return true. It
  affects only those checks: about 25 call sites in 5 assets per build, identified as in `pc_settings_hook.h` by
  the calling function's script size and the code position. Or compare the FKey's FName with the `EKeys`
  statics, which needs no site table.
- **(b) Keep sending the pad button for the menu keys only.** In gameplay those keys then also fire the pad's
  gameplay action: Enter would jump in Modern.
- **(c) Edit the checks' key in the pak.** That replaces the pad key, so the pad stops working there. Rejected.

### 8.5 Prompts

- The game's prompts read the active table row's sprite, which is a pad glyph per action (2.5). Under native
  keys, keyboard prompts would show the pad glyph of the current layout. The prompt is wrong whenever the keyboard
  key differs from the pad button's default keyboard key.
- `ue4_glyphs.py`'s Keyboard style redraws one atlas cell per **PS4 button**, but native binds are per
  **action**, and Cross holds both Jump (Modern) and `GUINext`.
- Showing the right key per action needs one cell per action: point each table row at its own sprite (a
  same-size import-index edit, while sprites are free) and redraw that cell with the action's key.
  - There are 16 atlas cells; about 11 gameplay rows and 5 menu rows need one each.
  - Sprites the table does not import (D-pad, sticks, Options) need the import-map extension (S3).
  - Fixed-sprite menu prompts (options pages) then show whatever their cell holds.
- The glyph style is chosen at start, so prompts do not follow the device in use; that is today's behaviour too.

### 8.6 Mouse, both devices, PS4 assumptions

- **Mouse look** is unchanged (sceMouse raw moves).
- **Mouse buttons** must stay out of Slate: a click the game received left the main menu deaf (T-MS2). Two
  options: keep them as pad buttons (today), or inject them as FKeys straight into `UPlayerInput` (gameplay only,
  `LeftMouseButton` statics exist). The second needs the player controller's input object (offline).
- **Keyboard and pad at once:** one player, one key state (inferred). This is the strongest point of this
  mechanism.
- **PS4 assumptions to watch (inferred):**
  - the `FKeyEvent` user index must be 0 (scePad user 1 is controller 0);
  - Slate keyboard focus is user 0's focus;
  - nothing on PS4 expects text input (no IME use was found for keys);
  - the port's overlay must stop injection while it captures input, and release every injected key on focus loss
    or menu open, as `hold_after_capture` does for pad buttons.

### 8.7 Size, risks, first experiment

- **Size, about 3-4 weeks in all:**
  - Offline (Ghidra, both builds): the handler's owner, `OnKeyDown` → `ProcessKeyDownEvent`, the PS4 key map
    question, `FKeyEvent` layout. 2-3 days.
  - Runtime: injection with auto-repeat, capture and focus rules, the `IsInputKeyDown` wrapper. About a week.
  - Pak: the keyboard ini and the developer key neutralizing. 2 days.
  - Launcher: the keyboard column becomes per action (about 20 actions plus axes), and old binds migrate. 2 days.
  - Prompts per action (optional, needs S3). 3-5 days.
  - Tests and launches.
- **Risks:**
  - Engine C++ internals per build (non-UFUNCTION addresses, struct layouts) where the port so far wraps only
    named natives.
  - The PS4 key-code tables may be empty: the `ProcessKeyDownEvent` route is then needed.
  - Live developer keys (the map screen's G edits the save).
  - The ini leftovers.
  - Prompts that do not match keyboard keys until the per-action cells exist.
- **First experiment (X-N1; offline work first, then one launch):**
  1. Offline, find the handler pointer's owner and `OnKeyDown` in 01.02.
  2. Opt-in runtime test: while the test key is held, call `OnKeyDown` / `OnKeyUp` for Space (key code 0x20, char
     ' ') once per press. Log `native key SpaceBar: handled=<bool>`.
  3. Pak: `DefaultInput.ini` override with `+ActionMappings=(ActionName="Jump",...,Key=SpaceBar)`.
  4. Launcher: Space unbound from Cross for the test, so it reaches the game only natively.
  - Expected: the test key makes Dan jump, and on a focused pause-menu button it accepts.
  - If `handled=0` and nothing happens, the key-code tables are empty; X-N2 then tries `ProcessKeyDownEvent`.
