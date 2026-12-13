Part of [plan-settings-menu](../plan-settings-menu.md) · section 05

## 5. Decisions for the user

1. **Open / close combo:** kept L2 + R3 (no new collision, every doc names it). `GOW3_MENU_PAD` changes it; a
   launcher box for it is not built (the launcher's Controls page would need a pad capture). Candidates: View +
   Menu (Back + Start: the game's touchpad and Options, both read), a Deck back paddle (only seen without Steam
   Input's own mapping).
2. **Menu size:** the menu follows the display (like the Load list), not `overlay_scale` ("Font size" stays the
   FPS overlay's). A separate "Menu size" setting can be added if the Deck test finds it small.
3. **Apply and restart** now asks for a second press within 3 s, with the mouse too (it used to restart on one
   click). It ends the game without saving.
4. **Square / Triangle** do nothing in the menu (no "defaults" action): resetting one row needs every setting's
   default in one table; the launcher has the defaults.
5. **Mouse binds** in the menu: only Circle / L1 / R1 on a non-left button.
