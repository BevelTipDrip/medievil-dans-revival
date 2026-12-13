# Study: the game's menus keep their buttons while gameplay binds are custom (2026-11-13)

Research only: nothing was built, launched or changed in the port or the game folders. Question (the user's): can
the game's own menus (title, pause, options, inventory, dialogs, ...) keep their default buttons while gameplay
binds are custom? Example: jump on Triangle, while Cross stays "accept" in menus; the same for keyboard keys.

**Follow-ups (sections 7-10):** the goal is keyboard-first with per-device maps kept. Section 7 covers
device-switched tables, additive keys and the cutscene skip; section 8 native keyboard input; section 9 a truth
table. **Section 10 is the current recommendation** and replaces sections 3-5's.

Status words: **found** = read in the game's data or the port's code; **confirmed** = seen in game in an earlier
run (quoted); **inferred** = UE 4.21 engine behaviour or reasoning, not seen. Nothing here is fixed or verified.

Evidence comes from both builds' paks (01.00 `C:\Users\Ty\MediEvil\Game Files\CUSA11227`, 01.02
`E:\MediEvil\CUSA11227-0102`) and eboots, read with the scratch tools listed at the end. Offsets are `.uexp` file
offsets; bytecode offsets are in-memory (`mem`) offsets from the scratch Kismet walker (`kis.py`, `NM=12`).

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Summary and recommendation](study-menu-static-binds/study-menu-static-binds-01-summary-and-recommendation.md) · 2026-11-13
- 02 · [1. How binds work today (found, port code)](study-menu-static-binds/study-menu-static-binds-02-how-binds-work-today.md) · 2026-11-13
- 03 · [2. How the game reads input (findings)](study-menu-static-binds/study-menu-static-binds-03-how-the-game-reads-input.md) · 2026-11-13
- 04 · [3. Approaches](study-menu-static-binds/study-menu-static-binds-04-approaches.md) · 2026-11-13
- 05 · [4. Keyboard](study-menu-static-binds/study-menu-static-binds-05-keyboard.md) · 2026-11-13
- 06 · [5. Recommendation and staged plan](study-menu-static-binds/study-menu-static-binds-06-recommendation-and-staged-plan.md) · 2026-11-13
- 07 · [6. Open questions for the user](study-menu-static-binds/study-menu-static-binds-07-open-questions-for-the-user.md) · 2026-11-13
- 08 · [7. Follow-up (2026-11-13): keyboard-first, per-device independence kept](study-menu-static-binds/study-menu-static-binds-08-follow-up.md) · 2026-11-13
- 09 · [8. Native keyboard input (the user's preferred idea)](study-menu-static-binds/study-menu-static-binds-09-native-keyboard-input.md) · 2026-11-13
- 10 · [9. Truth table](study-menu-static-binds/study-menu-static-binds-10-truth-table.md) · 2026-11-13
- 11 · [10. Updated recommendation (keyboard-first)](study-menu-static-binds/study-menu-static-binds-11-updated-recommendation.md) · 2026-11-13
- 12 · [Scratch tools and data](study-menu-static-binds/study-menu-static-binds-12-scratch-tools-and-data.md) · 2026-11-13
