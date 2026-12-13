Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 02

## 1. How binds work today (found, port code)

| Step | Where | What |
|---|---|---|
| Launcher | `launcher/medievil_launcher.py:194-198` `CONTROLS`, `:2018` `build_controls` | Per PS4 button, a KEYBOARD key, a MOUSE button and a GAMEPAD (SDL) button. Pad triggers are not remappable (`None`). Saved in the launcher's settings (`controls.key/pad/mouse`). |
| Environment | `:281-286` `control_map`, `:599-601` | Only the changed buttons: `GOW3_KEY_MAP` / `GOW3_PAD_MAP` / `GOW3_MOUSE_MAP` = `cross=Q,circle=Left Shift`. |
| run.py | `run.py:101-105` `prompt_controls`, `:248-259` | Passes the maps to `ue4_override.apply(..., controls=...)` for the prompt pictures only; the game process inherits the variables. |
| Runtime | `src/runtime_pad.c:151-176` default maps, `:195-232` `apply_button_map`, `:234-243` `load_button_maps` | A mapped PS4 button loses its default sources; `none` unbinds. |
| Game input | `:312-361` `sample_host`, `:616-624` `scePadReadState` | Gamepads (as mapped), keys and mouse buttons are ORed into one `OrbisPadData`. Keys also drive the sticks (WASD, arrows; not remappable). |
| Port menus | `:551-573` `menu_buttons`, `:492-509` `list_buttons`, `:519-534` fixed fallback keys | The ImGui settings menu and Load list read the same mapped buttons, plus arrows / Enter / Esc fallbacks for keys bound to nothing the menus use. |
| Prompts | `scripts/ue4_glyphs.py:210-235` `icons`, `scripts/ue4_override.py:589-594` | Each PS4 button's atlas cell is redrawn with the picture of the physical button or key mapped to it (study-glyphs.md). |

Result: the game only ever sees PS4 pad buttons, and a remap changes menus and gameplay alike (found). The
PS4 "enter button" system parameter is answered with Cross (`src/runtime_services.c:88`, study-glyphs.md 1.4).
