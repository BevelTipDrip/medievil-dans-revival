# Study: Dan stuck in level geometry at 237 FPS (P19, 2026-11-26)

Static analysis only: no launch, no build, no code edit. Builds: 01.02 (`out/eboot.elf`, image offsets = vaddr) and
01.00 (`research-data/fname-research-20261122/image_0100.bin`); XML patch addresses add 0x400000. Scripts and
disassembly dumps: `research-data/dan-stuck-research-20261126/` (on D:; `dscan.py` first, then `refs.py`,
`vtdiff.py`, `map0100.py` (01.02 -> 01.00 masked byte search), `cmp0100.py` (layout + rip targets in both builds)).
Builds on [study-physics-ai-tick.md](study-physics-ai-tick.md) section 5, [study-npc-tick-rate.md](study-npc-tick-rate.md)
3b / 3d and [study-sword-hit-effects.md](study-sword-hit-effects.md) 1.4.

Status words: **confirmed** = read in the eboot code here (01.02; 01.00 has the same instruction layout, matched by a
masked byte search with one hit per function); **found** = arithmetic or reasoning on top of confirmed code, not yet
seen in a run. **Fix B (`GOW3_DEPEN_MIN_MOVE`) and the Dan state trace S1 (`GOW3_DAN_TRACE`): fix built `f87f511` (section 8);
trace run 2026-11-26 (ten dumps, section 9). Fix D (`GOW3_DAN_UNSTICK`) and the trace's new triggers: fix built `5bafe27`
(section 9); run T8 2026-11-27, the user: Dan no longer gets stuck (section 10). Fix (b) (`GOW3_DAN_MIN_STEP`, the 30 FPS
minimum step-up probe, stand-off and move from rest) and fix D's downward search / stick guard: fix built `16b1d36`
(section 11); run T10: b3 fine, b1 juddered on stairs; b1 redesigned as a retry after a rejected step-up: fix built
(section 12); not run.**

The report (P19, plan-work-queue.md): the third wedge on the Sleeping Village level, fighting next to a wall, Dan
between a door frame and a drain pipe, frame times flat. The screenshot (`...Screenshot 2026.11.25 - 01.41.10.82.jxr`,
read here as a PNG) shows Dan on the raised stone kerb in front of an arched door, his sword sparking on the stone
arch, the drain pipe's spout sticking out at knee height on his right, a wooden post behind the pipe. No enemy in
view at that moment.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Summary](study-dan-stuck-p19/study-dan-stuck-p19-01-summary.md) · 2026-11-26
- 02 · [1. What moves Dan (eboot map)](study-dan-stuck-p19/study-dan-stuck-p19-02-what-moves-dan.md) · 2026-11-26
- 03 · [2. Penetration resolution in this build \[confirmed\]](study-dan-stuck-p19/study-dan-stuck-p19-03-penetration-resolution-in-this-build.md) · 2026-11-26
- 04 · [3. Frame-rate-dependent steps, ranked](study-dan-stuck-p19/study-dan-stuck-p19-04-frame-rate-dependent-steps-ranked.md) · 2026-11-26
- 05 · [4. Fixes](study-dan-stuck-p19/study-dan-stuck-p19-05-fixes.md) · 2026-11-26
- 06 · [5. Recommendation](study-dan-stuck-p19/study-dan-stuck-p19-06-recommendation.md) · 2026-11-26
- 07 · [6. Dan state trace (S1) design](study-dan-stuck-p19/study-dan-stuck-p19-07-dan-state-trace.md) · 2026-11-26
- 08 · [7. Repro and test plan](study-dan-stuck-p19/study-dan-stuck-p19-08-repro-and-test-plan.md) · 2026-11-26
- 09 · [8. Fix B and the Dan trace S1: fix built (2026-11-26)](study-dan-stuck-p19/study-dan-stuck-p19-09-fix-b-and-the-dan.md) · 2026-11-26
- 10 · [9. The 2026-11-26 dumps, the in-mesh wedge and fix D (fix built 5bafe27)](study-dan-stuck-p19/study-dan-stuck-p19-10-the-2026-11-26-dumps.md) · 2026-11-26
- 11 · [Open questions](study-dan-stuck-p19/study-dan-stuck-p19-11-open-questions.md) · 2026-11-27
- 12 · [10. Runs T7 / T8 (2026-11-27)](study-dan-stuck-p19/study-dan-stuck-p19-12-runs-t7-t8.md) · 2026-11-27
- 13 · [11. Fix (b): Dan's 30 FPS minimum steps (GOW3_DAN_MIN_STEP), fix built](study-dan-stuck-p19/study-dan-stuck-p19-13-fix.md) · 2026-11-27
- 14 · [12. Run T10: b1 judders on stairs; b1 redesigned as a retry (fix built)](study-dan-stuck-p19/study-dan-stuck-p19-14-run-t10-b1-judders.md) · 2026-11-27
- 15 · [13. T10b + T10d run (2026-11-27 20:18, fix (b) `=1` with the retry b1 `a5025ac`, fix D off)](study-dan-stuck-p19/study-dan-stuck-p19-15-t10b-t10d-run.md) · 2026-11-27
- 16 · [14. T10e and defaults (2026-11-27)](study-dan-stuck-p19/study-dan-stuck-p19-16-t10e-and-defaults.md) · 2026-11-27
