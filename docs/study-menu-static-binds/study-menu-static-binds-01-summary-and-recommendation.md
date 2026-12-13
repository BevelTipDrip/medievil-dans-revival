Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 01

## Summary and recommendation

- **The game already has the mechanism, and it keeps menus and gameplay apart.** Gameplay face-button actions
  are not in `DefaultInput.ini` (there they are `Key=None`). At run time the game instance reads a layout DataTable
  (`KeyRemapperTable_Classic` or `_Modern`, 19 rows) and calls `InputSettings.AddActionMapping` for each row
  (found). The menu actions `GUINext` (Cross) and `GUIBack` (Circle) are separate rows of the same table. The menus
  accept through UMG focus (Slate), go back through `GUIBack`, and navigate with D-pad actions that are fixed in the
  ini (found). Every gameplay prompt takes its picture from the same table row (`GetButtonIconForAction`, found).
- **Recommended: approach C. Edit the layout tables in the override pak, and leave the pad layer physical.** The
  runtime passes Cross as Cross. The table moves gameplay actions only: for example, Jump's row gets
  `Gamepad_FaceButton_Top` and the `SP_PS4_Triangle` sprite. `GUINext`, `GUIBack` and the other GUI rows stay as
  shipped. Menus, Slate accept, raw key checks and cheat codes keep the physical defaults. Prompts follow the table.
  Both tables and the game instance logic are byte-identical in 01.00 and 01.02 (found). A same-size edit (an FName
  index and an import index per row) covers the 11 keys and 13 sprites already in the table's name and import maps.
  Other keys (D-pad, L3, R3, Options) need a name-map extension or an extra ini mapping.
- **Approach A as framed (only `DefaultInput.ini`) cannot move face-button actions.** The ini can only add keys,
  because the table adds its key at run time on top of the ini's mappings. It is still useful for actions the table
  does not hold (Pause, ToggleForcedWalk, RecenterCamera) and for extra keys.
- **Approach B (detect "in a menu" and swap the pad map) is possible but fragile.** No single signal covers every
  menu. The candidate natives were found in both eboots (section 2.8). Pause, input mode and the game instance's
  menu flags each miss some screens, and every transition needs held-button handling.
- **Keyboard: C covers only part of it.** The game cannot receive keyboard FKeys: the eboot has no keyboard
  library, so every key reaches the game as one of the 16 PS4 buttons. With C, the keyboard and the pad share one
  gameplay layout. A key that moves between gameplay buttons while keeping its menu meaning is possible only as a
  permutation of the default keys (section 4). Fully independent keyboard gameplay binds with default menus need
  B, for the keyboard only.
- **First step (cheap, one launch, no runtime change):** an opt-in override-pak edit of `KeyRemapperTable_Modern`
  that swaps Jump and Attack1 (Jump on Square, Attack on Cross: a pairing Classic already ships for Cross). The
  run log carries one line. It tests the whole idea: Square jumps, Cross attacks in gameplay and still selects in
  every menu, Circle still backs. Section 5, T-SB1.
