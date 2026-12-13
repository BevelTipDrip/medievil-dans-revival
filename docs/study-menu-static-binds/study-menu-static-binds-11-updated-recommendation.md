Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 11

## 10. Updated recommendation (keyboard-first)

1. **Target: native keyboard input (N).** It gives full per-device independence with no device switching, which
   is the only mechanism with both devices working at once (row 19). Keyboard binds become per-action UE4
   mappings, the game's menus get keyboard keys natively, and Classic / Modern affects the pad only.
   - Its costs: engine-internal addresses (offline), an `IsInputKeyDown` wrapper for the raw menu checks, ini
     cleanup, neutralizing developer keys (the map screen's G), and prompts that stay pad glyphs until per-action
     cells exist.
   - Stage it: offline find, then **X-N1** (one Space press, ini `Jump=SpaceBar`, a log line with the handled
     flag). It decides feasibility before any launcher work.
2. **Fallback if X-N1 / X-N2 fail: per-device tables (T, 7.1),** staged X1 → X2 → X3.
3. **Optional quick win: additive keys (A, 7.2),** about 1 day, valid under any of them.
4. **Pad:** stays on today's map, or the static C-c table if the user wants pad remaps to leave menus alone.
5. **Cutscene skip:** option 1 (fixed, menu-side). Under N, Escape is bound to `GUIBack` in the ini, and the
   FMV / intro raw Circle is covered by the `IsInputKeyDown` wrapper.
6. **T-SB1** (pak table edit) stays the cheapest proof that tables drive gameplay; it matters for T and C, not
   for N.

**Open questions for the user:**

1. The keyboard menu set under N: Enter + Space accept, Escape back, arrows navigate, plus keys for categories and
   subtabs?
2. Escape on `Pause` as well as `GUIBack`?
3. Should keyboard prompts show the right key per action (S3 work), or are pad glyphs acceptable at first?
4. Mouse buttons: keep them as pad buttons, or move them to native gameplay-only keys?

**The user's answers (2026-11-13):**

1. Keyboard menu set: W/A/S/D and the arrows navigate, Escape goes back, Enter and Space accept, Q / E change
   tabs. (WASD in menus is not Slate's default navigation: it needs its own mappings, checked during X-N work.)
2. Escape also opens and closes the pause menu, if possible.
3. Pad glyphs are fine for the first setup; once N works, keyboard key glyphs replace them for consistency.
4. Mouse buttons go the same native route as the keyboard: mouse navigation is planned for the game's menus and
   ours.
5. Both devices at once under the fallback: decided only if the fallback is needed.
6. Cutscene skip stays fixed on Circle unless that adds difficulty.
