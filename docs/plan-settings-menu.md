# Plan: the settings menu in the game's look, usable with a pad alone (2026-11-12)

Work queue item 5 (the overlay "restyled to the game's look") and the user's request of 2026-11-12: the port's
settings menu (the "Insert menu", `gpu/shim/gow3_overlay.cpp`) drawn like the Load list already is, and fully
usable with a controller. Branch `menu-redesign` from `fsr` `b4e3620`. Card:
[runtime/settings-menu](../patches/runtime/settings-menu.md).

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [1. What exists (found 2026-11-12, code at `b4e3620`)](plan-settings-menu/plan-settings-menu-01-what-exists.md) · 2026-11-12
- 02 · [2. Design](plan-settings-menu/plan-settings-menu-02-design.md) · 2026-11-12
- 03 · [3. Risks](plan-settings-menu/plan-settings-menu-03-risks.md) · 2026-11-12
- 04 · [4. Test plan for the user (each launch needs the user's go)](plan-settings-menu/plan-settings-menu-04-test-plan-for-the-user.md) · 2026-11-13
- 05 · [5. Decisions for the user](plan-settings-menu/plan-settings-menu-05-decisions-for-the-user.md) · 2026-11-12
- 06 · [6. Steps](plan-settings-menu/plan-settings-menu-06-steps.md) · 2026-11-12
- 07 · [7. State](plan-settings-menu/plan-settings-menu-07-state.md) · 2026-11-13
- 08 · [8. T-SM1-T-SM3 (2026-11-12, `409a71d`, Windows, 4K fullscreen, keyboard prompts with mouse binds)](plan-settings-menu/plan-settings-menu-08-t-sm1-t-sm3.md) · 2026-11-13
- 09 · [9. The reorganisation (2026-11-13, fix built, not run)](plan-settings-menu/plan-settings-menu-09-the-reorganisation.md) · 2026-11-13
- 10 · [10. The user's decisions on the report (2026-11-13, fix built, not run)](plan-settings-menu/plan-settings-menu-10-the-users-decisions.md) · 2026-11-13
