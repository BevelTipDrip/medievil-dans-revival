Part of [plan-settings-menu](../plan-settings-menu.md) · section 03

## 3. Risks

- Fonts: Champ Fleury lacks some characters (the menu texts are ASCII; the about row prints the game serial and
  version: ASCII). Missing glyphs draw as ImGui's fallback box.
- ImGui 1.92 dynamic fonts: every size used rasterises glyphs on demand (once). Many sizes (the shrink-to-fit of
  long values) add atlas entries; sizes are rounded to whole pixels to limit that.
- The opening combo can still reach the game: the game reads the pad on its own thread, so R3 (pressed second)
  may be seen once before the event opens the menu (as before). R3 first then L2 gives the game R3 alone first.
- The menu doubles the frame rate's work while open (work queue: ~60 frames a second while open); unchanged.
- A save list and the menu never show together: `HandleChoiceEvent` takes every event while a list is open (as
  before), and the menu's poll runs only while the menu is open.
- `StyledChoiceBox` and the menu share `choice_style`; the save list's look must not change (it does not use the
  new L1 / R1 textures).
