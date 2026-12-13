Part of [plan-settings-menu](../plan-settings-menu.md) · section 01

## 1. What exists (found 2026-11-12, code at `b4e3620`)

**The menu.** One ImGui window (`Menu()`): title "MediEvil (Home / R3+L2)", a tab bar (Game, Controls, Image,
Performance, Overlay), a scrolling body of two-column tables (`BeginRows`: name left, widget right), a footer with
the hovered item's help (`Help()` -> `footer_help`), the restart notice with "Apply and restart", a Close button.
Row helpers: `CheckRow` (checkbox), `ChoiceRow` / `IndexChoiceRow` (combo), `SliderRow` (int slider),
`NumberRow` (float slider + typed box: mouse sensitivity and ratio), `MultiplierRow` (God of War III only),
`InfoRow`; custom rows: render scale (slider and - / + buttons, applied 0.3 s after the last step), graphics
quality (combo, "Custom" when nothing matches), the four "Game resolution now" buttons, the Overlay tab's seven
item checkboxes beside a live preview at the overlay's own font size (`overlay_scale`, "Font size").
There is no frame-time graph in the code (the Overlay tab's "Frametime" item is a number); nothing to keep there.

**Its input today.** Keyboard: the menu key (`GOW3_MENU_KEY`, Insert by default; the user uses Home) toggles, Esc
closes; every other key goes to ImGui, whose keyboard navigation is on (arrows move ImGui's own focus, Space /
Enter activate). Pad: R3+L2 toggles (`HandleEvent`, raw SDL events); while open, SDL gamepad events go to ImGui's
gamepad navigation (`KeyFromGamepad`): D-pad moves, A activates, L1 / R1 switch tabs; the left stick does nothing;
a combo needs A to open, then the D-pad inside its popup; a slider needs A, then left / right. Q / E switch tabs.
While open, `CapturesInput()` holds the game's pad neutral (`sample_host`), the cursor shows and the game's
mouse is let go (window.cpp `UpdateCursor`), and buttons still held at close stay hidden from the game until
released (`hold_after_capture`).

**The Load list (how the game look is done).** `StyledChoiceBox` draws with `ImDrawList` straight onto the
foreground: the Options menu frame (`menu/frame_options.png`, 1181x870, opaque fill under its middle), the title
in the game's title font (Fontesque) as "-LOAD GAME-", the rows in the text font (Champ Fleury), colours Cream
(240,234,220), Gold (245,196,30), Green (72,226,42), Dim (176,166,150), White; the chosen row gets a faint gold
fill (255,214,120,26); a thin scroll bar; the prompts under the frame: icon 50 + label 36 frame pixels, "SELECT /
GO BACK / DETAILS". All sizes are in the frame's pixels times `u` = drawn height / 870.
Assets: `scripts/game_ui_assets.py` reads them from the player's own paks at each start into
`user/cache/game_ui/` (frame, every PS4 prompt `prompts/PS4_*.png` 100x100, the two fonts); `run.py` then runs
`ue4_glyphs.overlay_prompts`, which writes `prompts/style/Cross|Circle|Square.png` in the chosen prompt style
(`button_prompts`: PlayStation = the game's, Xbox / keyboard = the CC0 pack's icon of the bound button or key,
mouse icons for mouse binds with "Prefer mouse binds for glyphs"). `gow3gpu_choice_style` (gow3gpu.cpp) loads
them once, on the game thread, when the first save list opens (`runtime_services.c`); all files or the plain look.
Input: the list polls the runtime's buttons every presented frame (`PollChoiceInput` -> `list_buttons` in
`runtime_pad.c`: pad, keyboard and mouse binds as mapped, the left stick as up / down, scripted input), plus SDL
key events for the arrows, Enter, Esc. The prompts follow the binds because the input is the mapped PS4 buttons.
