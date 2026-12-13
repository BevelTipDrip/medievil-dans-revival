---
id: options-menu-settings-row
kind: issue
title: "Live settings in the game's own menu: a row in the Options menu itself (structural pak edit, S7)"
state: open
priority: low
opened: 2026-11-03
updated: 2026-11-12
aliases:
  - QoL 5
cards:
  - "[[settings-menu]]"
  - "[[pc-settings-entry]]"
docs:
  - plan-settings-menu.md
  - study-pc-settings-entry.md
  - plan-live-switches.md
---
## Now (2026-11-12)

The queue (2026-11-12): the settings menu in the game's look, usable with a pad alone (branch menu-redesign,
`GOW3_MENU_PAD`), built, not run; the pause menu's hidden button shown as "PC Settings", opening it
(`pc_settings_entry`, default on), fix built, not run. Waiting: a row in the Options menu itself (a structural package
edit, S7). The cards settings-menu and pc-settings-entry are active and on by default, so the "not run" states look
stale; the open part is the Options-menu row. Low priority.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's quality-of-life list" item 5.
- Tests T-SM1-T-SM8 (plan-settings-menu.md), T-PC1 (study-pc-settings-entry.md).

## Timeline

- 2026-11-03: QoL item 5 (low priority): one item in the game's pause menu that opens the overlay, restyled to the
  game's look.
- 2026-11-12: the settings menu redesign built (branch menu-redesign); the "PC Settings" pause-menu item fix built;
  the Options-menu row waits on S7.
