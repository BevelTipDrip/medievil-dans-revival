---
id: linux-test-link
kind: issue
title: Linux build.sh --test does not link (test_pad.c pulls in the mouse and menu code)
state: open
opened: 2026-11-17
updated: 2026-11-17
aliases: []
cards:
  - "[[python-test-upkeep]]"
---
## Now (2026-11-17)

Found 2026-11-17 building the Deck release AppImage: `tests/test_pad.c` includes `runtime_pad.c`, which since 1.3.6
calls the mouse code (`runtime_mouse_enabled`, `runtime_mouse_buttons`), `runtime_ue4_setres_poll` and the in-game
menus (`gow3gpu_choice_set_input`, `gow3gpu_menu_set_input`); the `gamepad` -> `gamepads[]` rename fixed (bda5f7f).
Needs stubs, then a check that its assertions still hold; the other Linux tests behind it (runtime-test, sema-test,
file-mods, ...) not reached yet.

## Evidence

- Work queue row (history): "Linux build.sh --test does not link".

## Timeline

- 2026-11-17: found (WSL build of bda5f7f).
