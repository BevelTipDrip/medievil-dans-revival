Part of [plan-settings-menu](../plan-settings-menu.md) · section 04

## 4. Test plan for the user (each launch needs the user's go)

Windows first, then the Deck. Settings to note before: `button_prompts` (launcher > Controls > In-game button
prompts) and whether a pad is connected.

- **T-SM1 Look (Windows, 4K or 1440p).** Open with the menu key. Expect the game's frame, "-SETTINGS-", the tab
  strip with L1 / R1 icons, green section headings, rows in the game font, the prompt bar under the frame. Visit
  all five tabs. Look for: clipped or overlapping text, a value running into the scroll bar, boxes instead of
  letters, the preview on the Overlay tab at the overlay's size. Screenshot each tab (F12).
- **T-SM2 Mouse and keyboard (Windows).** Mouse: move over rows (the highlight and help follow), click toggles, click
  a choice's arrows and value, drag sliders (Sharpening strength, Render scale: the scene changes once let go),
  type a sensitivity in the box, wheel-scroll the Performance tab, click tabs and the prompts. Keyboard: arrows
  move and change, Enter changes, Q / E and the L1 / R1 keys switch tabs, Esc closes. Expect: no double changes
  (a toggle clicked once flips once), the game does not move or attack while the menu is open, the mouse look
  comes back on close.
- **T-SM3 Pad (Windows, Xbox or DualSense).** Hold L2, press R3: the menu opens; the game does not react to the
  R3 (no debug menu, no camera recentre). D-pad and left stick: up / down move (held: repeat), left / right
  change; render scale held right speeds up and applies once let go; Cross changes; L1 / R1 switch tabs; Circle
  closes, and the game does not get that Circle (Dan does not act). With `button_prompts=xbox` the prompts show
  A / B / LB / RB; PlayStation: the game's icons; keyboard style: the bound keys (and mouse icons with "Prefer
  mouse binds").
- The tests planned here after T-SM3 (Apply and restart, Load list, plain look, Steam Deck, custom combo) were
  never run; they are replaced by the list in section 9.6, which reuses the IDs from T-SM4 on.
