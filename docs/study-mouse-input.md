# Study: raw mouse camera and mouse menus (2026-11-03)

Research only: no build, no launch, no code change. The question (the user's words): real raw-mouse camera
control, not a clunky "mouse to joystick" feel, plus mouse navigation in the game's menus; 8000 Hz is probably
excessive. Everything below was read statically from the 01.02 eboot (`out/eboot.elf`, written by `prepare.py`
from `E:\MediEvil\CUSA11227-0102`; its r.SetRes slot is 0x5c28368, the 01.02 value in `scripts/ue4_override.py:35`)
and from the paks of both builds. Addresses are guest offsets (ELF virtual addresses, image base 0, the same space
as `ue4_override.setres_slot`); add 0x400000 for the Ghidra project.

Markers: **read** = seen in the eboot, a pak or source; **inferred** = reasoning, not seen. Nothing here is
"verified" in this project's sense (the user confirming it in game); every claim that matters has a test in the
step plan (section 7).

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [1. Summary](study-mouse-input/study-mouse-input-01-summary.md) · 2026-11-11
- 02 · [2. sceMouse: the API and how UE4 uses it](study-mouse-input/study-mouse-input-02-scemouse-the-api-and-how.md) · 2026-11-11
- 03 · [3. The game's input config and camera](study-mouse-input/study-mouse-input-03-the-games-input-config.md) · 2026-11-11
- 04 · [4. Design options](study-mouse-input/study-mouse-input-04-design-options.md) · 2026-11-11
- 05 · [5. Lessons from MGS2 (read: `C:\Users\Ty\MGS2-Lab\MGSHDFix\research\docs\mouse-input.md`)](study-mouse-input/study-mouse-input-05-lessons-from-mgs2.md) · 2026-11-11
- 06 · [6. Bloodborne's mouse look, compared (read, `bloodborne_pc` at 3c57da4)](study-mouse-input/study-mouse-input-06-bloodbornes-mouse-look-compared.md) · 2026-11-11
- 07 · [7. Step plan (smallest first; each step one change, one launch with the user's go)](study-mouse-input/study-mouse-input-07-step-plan.md) · 2026-11-11
- 08 · [7b. Step results](study-mouse-input/study-mouse-input-08-step-results.md) · 2026-11-11
- 09 · [8. Open questions](study-mouse-input/study-mouse-input-09-open-questions.md) · 2026-11-11
- 10 · [Method notes](study-mouse-input/study-mouse-input-10-method-notes.md) · 2026-11-11
- 11 · [Decision (the user, 2026-11-03)](study-mouse-input/study-mouse-input-11-decision.md) · 2026-11-03
