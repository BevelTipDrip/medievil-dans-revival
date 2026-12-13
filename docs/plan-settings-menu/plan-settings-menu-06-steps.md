Part of [plan-settings-menu](../plan-settings-menu.md) · section 06

## 6. Steps

1. This plan (commit).
2. Runtime: `menu_buttons` (pad, keys with the fixed menu keys, stick 4-way, mouse binds for Circle / L1 / R1,
   scripted) and `gow3gpu_menu_set_input`; test_pad_map.c cases for the key rules.
3. Overlay: the navigation model and its input (poll, repeat, tabs, close, focus, help, scroll) on the plain look;
   ImGui navigation off; `GOW3_MENU_PAD`.
4. Overlay: the styled look (frame, title, tabs, rows, prompts, pinned restart row); style loaded at start;
   L1 / R1 prompts (ue4_glyphs.py `OVERLAY`, gow3gpu.cpp).
5. Card, INDEX, work queue.
