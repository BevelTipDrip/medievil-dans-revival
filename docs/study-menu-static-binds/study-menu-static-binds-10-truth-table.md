Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 10

## 9. Truth table

**Assumptions:**

- Controllers: menus on the physical defaults; gameplay from the stock table, or the pad's own static table
  (section 3, C-c) if the pad is remapped.
- Keyboard: an enforced menu set.
  - Native (**N**): Enter / Space accept, Escape back, arrows navigate, plus the ini menu keys.
  - Device-switched table (**T**) and additive keys (**A**): the 16 default keys on their default PS4 buttons.
- Keyboard gameplay binds come from N, T or A.

**Marks:** ✓ works as intended; ~ works with a stated cost; ✗ breaks. "Prompt" is what the game's prompt shows,
with the Keyboard glyph style where the keyboard is used; "pad glyph" means the PS4 or Xbox picture.

| # | Device | Context | Bind | N: behaviour / prompt | T: behaviour / prompt | A: behaviour / prompt |
|---|---|---|---|---|---|---|
| 1 | Pad only | gameplay | default (Classic or Modern) | ✓ stock / pad glyph | ✓ stock table / pad glyph | ✓ / pad glyph |
| 2 | Pad only | game menus, pop-ups, skip | any | ✓ physical defaults / pad glyph | ✓ | ✓ |
| 3 | Pad only | port ImGui menus | any | ✓ fixed menu buttons | ✓ | ✓ |
| 4 | Keyboard only | gameplay | default | ✓ ini defaults / ~ pad glyph unless per-action cells | ✓ table = stock / ✓ default key | ✓ / ✓ default key |
| 5 | Keyboard only | game menus (pause, options, title) | any | ✓ Enter/Space accept, arrows, Escape back (ini) / ~ menu prompt cell (one key per cell) | ✓ Space, LShift, IJKL ... / ✓ | ✓ / ✓ |
| 6 | Keyboard only | inventory, bestiary (raw pad checks) | any | ~ needs the `IsInputKeyDown` wrapper (else ✗ held-shoulder and bestiary navigation) / ~ | ✓ keys send pad bits / ✓ | ✓ / ✓ |
| 7 | Keyboard only | pop-ups in gameplay (lost soul dialog, confirmations, books) | any | ✓ Slate accept + `GUIBack` / ~ | ✓ / ✓ | ✓ / ✓ |
| 8 | Keyboard only | new item splash (raw Cross/Circle) | any | ~ wrapper needed, else ✗ (cannot dismiss) | ✓ | ✓ |
| 9 | Keyboard only | cutscene skip: sequences (`GUIBack`) | any | ✓ Escape (ini) / ~ prompt from the `SkipSequence` row | ✓ LShift / ✓ | ✓ / ✓ |
| 10 | Keyboard only | cutscene skip: FMV, intro text (raw Circle) | any | ~ wrapper, else ✗ | ✓ | ✓ |
| 11 | Keyboard only | port ImGui menus | any | ✓ (runtime reads keys; no injection while open) | ✓ | ✓ |
| 12 | Keyboard only | gameplay | gameplay key moved onto a default menu key (Attack on Space) | ✓ Space attacks; in menus Slate accepts and gameplay listeners are blocked / ~ prompt | ✓ Space sends Cross; keyboard table puts Attack on Cross / ✓ | **✗** not expressible: Space must stay Cross |
| 13 | Keyboard only | game menus | same bind as 12 | ✓ Space still accepts | ✓ | ✗ (see 12) |
| 14 | Keyboard only | gameplay | gameplay key on a non-menu key (Jump on G) | ✓ / ~ prompt | ~ G takes a free slot (Square preferred); the freed default key also jumps / ✓ cell redrawn G | ~ G added to Jump's slot / ~ cell shows the default key |
| 15 | Keyboard only | game menus | same as 14 | ✓ G does nothing in menus | ~ G acts as its slot's button (none for Square; accept if it got Cross) | ~ G acts as Jump's slot (Modern: Cross, so G accepts) |
| 16 | Keyboard only | gameplay | action left unbound | ✓ no ini key | ✓ row key `None` | **✗** a default key cannot be removed without losing its menu use |
| 17 | Keyboard only | gameplay | two actions on one key | ~ both fire (as on a PC); game conflicts as in Classic R1; warn | ~ two rows on one slot | ~ only if the stock table already shares that slot |
| 18 | Keyboard only | Classic ↔ Modern switched in Options | custom | ✓ keyboard unaffected (per action) | ✓ the runtime re-applies the keyboard table after the game's apply / ~ one frame of stock | ~ meaning of extra keys follows the layout |
| 19 | Both at once | gameplay | custom keyboard, stock pad | ✓ both work together (one player) | **✗** the table belongs to the first device; the other device's presses act under it | ✓ |
| 20 | Both at once | game menus | any | ✓ | ✓ menus are fixed on both | ✓ |
| 21 | Switching mid-game | gameplay | custom keyboard | ✓ nothing to switch | ~ switches on a press edge with nothing held; held across is blocked (see 19) | ✓ |
| 22 | Switching mid-game | game menus | any | ✓ | ✓ (the table is irrelevant in menus) | ✓ |
| 23 | Any keyboard | prompts with the PlayStation / Xbox style | any | ~ pad glyphs | ~ pad glyphs | ~ pad glyphs |
| 24 | Pad only | gameplay | pad remapped (C-c static table) | ✓ / ✓ pad glyph of the moved button | ✓ pad table = C-c / ✓ | ✓ / ✓ |
| 25 | Keyboard only | map screen | G pressed | **✗ marks the level completed** unless the G key event is neutralized in the pak or never injected | ✓ (G sends a pad bit or nothing) | ✓ |

Rows that break: N 25 (until neutralized), and N 6/8/10 without the wrapper; T 19 (both at once); A 12, 13 and 16
(the user's own example cannot be expressed).
