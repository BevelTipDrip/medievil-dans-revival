Part of [plan-settings-menu](../plan-settings-menu.md) · section 02

## 2. Design

### 2.1 Look (when the game UI cache is there)

```
                 ~~~~ frame (game's Options frame, 86% of the height, 3% down) ~~~~
   |                              -SETTINGS-                                    |  title font, White
   |   [L1]   GAME   CONTROLS   IMAGE   PERFORMANCE   OVERLAY   [R1]           |  tabs: Gold = current
   |   ----------------------------------------------------------------------  |
   |                            -DISPLAY-                                       |  section: Green
   |  > Display mode                         <  Borderless window  >        |  |  focused row: gold fill,
   |    VSync                                <  On  >                       |  |   Gold label and value
   |    Sharpening strength                  [=========------]  75%         |  |  slider: track + value
   |    Game image                           3840 x 2160                    |  |  info: Dim
   |    (wrapped notes in Dim)                                              |  |  thin scroll bar
   |  ----------------------------------------------------------------------   |
   |   3 changes need a restart:  APPLY AND RESTART                            |  pinned row (only then)
   |   Help for the focused row, up to three lines (Cream)                     |
                 ~~~~                                                ~~~~
              [X] SELECT        [O] GO BACK        [L1][R1] CHANGE TAB             prompts, clickable
```

- The same frame, fonts, colours and prompt layout as the Load list; the frame is larger (86% of the height
  instead of 76%: more rows) and keeps its proportions; everything is sized in frame pixels times `u`.
  At 1280x800 (Deck) the row text is 28 * 0.79 = 22 px, help 24 * 0.79 = 19 px; at 720p 20 / 17 px; at 4K 60 px.
- Row types: toggle (`<  On  >`), choice (`<  value  >`, a value too wide for its column is drawn smaller),
  slider (track with a gold fill and the value; the mouse sensitivity and ratio keep their typed box), info (Dim,
  not focusable), buttons (the four game resolutions: the selected one Gold), action ("Reset all to 1x", God of
  War III only). Section headings "-NAME-" in Green. Notes stay ImGui wrapped text in the game font and colours.
- The FPS overlay preview stays in the overlay's own font at its own size (`overlay_scale`), so "Font size" still
  shows what it changes. The menu itself does not follow `overlay_scale` (see Decisions).
- Plain look (no cache, or a file missing): today's ImGui window, plus the pad navigation below, the focus
  highlight (a gold row background) and the focused row's help in the footer.

### 2.2 Controls

| | Pad (PS4 names; Xbox in brackets) | Keyboard | Mouse |
|---|---|---|---|
| Open / close | **L2 + R3** (LT + RS), unchanged; `GOW3_MENU_PAD` changes it | menu key (Insert / launcher), unchanged | - |
| Move between rows | D-pad or left stick up / down (repeats when held) | arrows, or the keys bound to the D-pad | moving over a row focuses it |
| Change a value | D-pad or left stick left / right (choices step, sliders step, toggles Off / On; held: repeats, sliders speed up after 1.2 s) | arrows left / right | click: toggle flips, choice arrows step, value cycles; drag a slider; type in the number box |
| Change / press | Cross (A): toggles flip, choices go to the next value (wrapping), buttons press | Enter, or the key bound to Cross | click |
| Back / close | Circle (B) | Esc, Backspace, or the key bound to Circle | GO BACK prompt; a non-left mouse button bound to Circle |
| Tabs | L1 / R1 (LB / RB) | Q / E, or the keys bound to L1 / R1 | the tab names, the L1 / R1 icons; a non-left mouse button bound to L1 / R1 |
| Apply and restart | focus the pinned row, Cross twice within 3 s | Enter twice | click twice |

- One input path for pad and keys, as the Load list: the overlay polls the runtime's mapped PS4 buttons every
  presented frame (`menu_buttons`, new in runtime_pad.c): pad buttons as mapped, keyboard keys as mapped, the left
  stick as a 4-way D-pad, scripted input (`GOW3_PAD_FILE`), and fixed menu keys (arrows, Enter, Esc, Backspace,
  Q, E). A fixed key counts only when it is not bound to a button the menu uses (the D-pad, Cross, Circle, L1, R1):
  with the default binds Enter is Options (unused) so it is Cross here; Q / E are Triangle / Square (unused) so
  they are L1 / R1 here. One bitmask, so a key that is both bound and fixed is still one press.
- Mouse binds: only Circle, L1 and R1, and never the left button (the pointer's): a left-click bound to Cross or
  Circle would act twice or close the menu at every click.
- ImGui's own keyboard and gamepad navigation are switched off (their focus and Space / A activation would double
  the menu's). ImGui still gets the keys while a number box is being typed in; the menu's input waits meanwhile.
- The game sees none of it: `CapturesInput()` is unchanged (menu open), so the pad stays neutral and buttons
  held at close stay hidden until released. Buttons held when the menu opens (the opening combo) wait for release.
- Focus: rows are numbered in the order a tab draws them; one focus per tab, kept while the menu is closed. The
  focused row is scrolled into view when the pad or keys moved it (the first row scrolls to the top, the last to
  the bottom so the notes under it show). Disabled rows can be focused (their help says why) but do not change.
- Open / close combo: L2 + R3 stays the default (documented in the README, launcher and ini header). MediEvil's
  R3 is the debug menu button (and RecenterCamera on 01.02); L2 alone is not a menu action. `GOW3_MENU_PAD` takes
  SDL gamepad names joined by `+` (`back`, `guide`, `misc1`, `paddle1`-`paddle4`, `leftstick`, `rightstick`,
  `lefttrigger`, `righttrigger`, ...), all held; an unknown name keeps the default. Not in the launcher yet.

### 2.3 Assets

| File in `user/cache/game_ui/` | From | Used for |
|---|---|---|
| `menu/frame_options.png`, `fonts/title.ttf`, `fonts/text.ttf` | game paks (game_ui_assets.py), as now | frame, title, text |
| `prompts/style/Cross.png`, `Circle.png`, `Square.png` | overlay_prompts, as now | SELECT, GO BACK (Square: Load list) |
| `prompts/style/L1.png`, `R1.png` (new) | overlay_prompts (`OVERLAY` + L1 / R1), else the game's `prompts/PS4_L1.png` / `PS4_R1.png` (already in the cache) | CHANGE TAB, the tab strip |

No new game asset is extracted: the cache already holds every PS4 prompt. The style is loaded at start (a
background thread once the overlay exists), no longer only when the first save list opens, so the menu has it
from the first open; still all files or the plain look.
