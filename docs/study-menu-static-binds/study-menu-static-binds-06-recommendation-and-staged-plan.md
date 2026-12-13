Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 06

## 5. Recommendation and staged plan

| Step | Work | Proves | Launch |
|---|---|---|---|
| **S0** | `ue4_override.apply`: opt-in test switch (e.g. `GOW3_TEST_LAYOUT=1` in extra-env.txt) that writes an edited `KeyRemapperTable_Modern.uexp` (four 4-byte swaps, see the note). The summary line ("Render resolution: ...") adds "gameplay layout test (Modern: Jump on Square, Attack on Cross; menus unchanged)". Unit test. | the table is read from the pak; menus and gameplay separate | **yes (T-SB1)** |
| S0b | Optional, the next launch: `DefaultInput.ini` override adds `+ActionMappings=(ActionName="Jump",...,Key=Gamepad_LeftThumbstick)` | ini overrides of input load and survive the table (A) | yes (T-SB2) |
| S1 | `scripts/ue4_layout.py`: table walker (offsets per row, both tables), C-c translation from the pad column, Button Layout label permutation, ini lines for Pause / L3 / R3; launcher switch "Game menus keep their default buttons"; run.py stops passing the pad permutation to the runtime when it is on; glyph rules (PlayStation style: identity cells; the table sprites carry the move); patch card, tests | gamepad remaps in gameplay only | yes (T-SB3 on 01.02, T-SB4 on 01.00, T-SB5 Deck) |
| S2 | Keyboard rule (section 4) and the launcher's warnings (shared buttons, keyboard vs pad conflict) | | yes |
| S3 | Package writer: name and import map extension (D-pad, L3, R3, Options keys and sprites) | any pad button for any action | yes |
| S4 | Only if the user wants independent keyboard gameplay binds: B for the keyboard, starting with `SetGamePaused` + `SetInputMode_*` wrappers in trace mode (log only) over a play session, before any switching | | several |

Note on S0's bytes (found, the same in both builds):

| Row | Field | Offset | Before | After |
|---|---|---|---|---|
| Jump | key | 0x07db | `37000000` (55, `Gamepad_FaceButton_Bottom`) | `38000000` (56, `Gamepad_FaceButton_Left`) |
| Jump | sprite | 0x09c6 | `eeffffff` (-18, `SP_PS4_Cross`) | `e9ffffff` (-23, `SP_PS4_Square`) |
| Attack1 | key | 0x0d6c | `38000000` | `37000000` |
| Attack1 | sprite | 0x0f57 | `e9ffffff` | `eeffffff` |

**Edit by offset, not by pattern:** the 16 bytes around Jump's key and sprite also occur in the GUINext row
(both are Cross). A find-and-replace would hit both rows and move menu accept. Check each row's `actionName`
first (Jump at 0x06ce, Attack1 at 0x0c5c) and the four old values, and raise on any mismatch.

### T-SB1 (S0; 01.02, the user's daily build; one launch)

Settings: extra-env.txt `GOW3_TEST_LAYOUT=1`; launcher gamepad and keyboard columns at their defaults.

1. Load a save. In the pause menu, choose Options > Button Layout and switch to **Modern** if it is not already.
   Expected: Cross selects in every menu step, Circle backs out.
2. Back in the level: **Square jumps, Cross attacks.** Circle (Attack2), Triangle (Interact / swap weapon) and R1
   (Block) are unchanged.
3. Pause: Cross selects, Circle closes. Inventory (touchpad): Cross uses, Circle exits, L1/R1 change category.
4. Open a dialog (a gargoyle or a book) and a confirmation pop-up (Quit to Map, then No): Cross and Circle as
   before.
5. Options > Button Layout: switch to **Classic** (expected: the stock Classic, Cross attacks and Circle jumps),
   then back to Modern (Square jumps again). This proves the unbind and rebind leave nothing behind.
6. If a tutorial prompt or the Book shows the jump button, expected: Square.

Collect: the run log (the override line) and a note per step. Known and expected: the Button Layout page still
labels Cross "Jump" (S0 does not edit its labels).

T-SB2 (S0b): L3 jumps and still toggles walking. Collect the log.
