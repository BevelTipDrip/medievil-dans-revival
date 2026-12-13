# Study: every performance patch, audited for the Steam Deck and slower hardware (2026-11-04)

Status: read-only research (docs, code on `deck-lab` `0bb5a01`, git log of `lab` / `deck-lab`, Deck logs in `data/`).
Nothing built, launched or changed. Parent: [plan-linux-deck.md](plan-linux-deck.md) ("Direction (the user,
2026-11-03)": the "Deck audit of the PC fixes"). This page builds on, and does not redo:
[study-deck-rescore-rejected.md](study-deck-rescore-rejected.md) (the **unshipped** ideas: its A1-A14, B, C, D rows),
[study-stage-b-per-draw.md](study-stage-b-per-draw.md) (C1-C11), [study-deck-other-threads.md](study-deck-other-threads.md),
[study-deck-platform-optimization.md](study-deck-platform-optimization.md), [study-deck-apu-deep-dive.md](study-deck-apu-deep-dive.md),
[study-deck-memory-budget.md](study-deck-memory-budget.md), [design-u5-deck-memory.md](design-u5-deck-memory.md) section 13,
[fix-inventory.md](fix-inventory.md) (the PC evidence for every shipped fix).

Marks: **[measured: source]**, **[code: file:line]** (paths under `gpu/shadps4/video_core/` unless they start with
`src/`, `gpu/shim/`, `scripts/`, `patches/`, `gpu/shadps4/core/`, `gpu/shadps4/common/`), **[inferred]** (reasoning or
estimate). "Deck" numbers are the heavy graveyard view at 720p / 67%, Low, ~1,400 draws, ~65 FPS, stage B ~91% busy
(E1, plan-linux-deck.md:1035-1038) unless named.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Short answer](study-deck-patch-audit/study-deck-patch-audit-01-short-answer.md) · 2026-11-04
- 02 · [0. Cost model used](study-deck-patch-audit/study-deck-patch-audit-02-cost-model-used.md) · 2026-11-04
- 03 · [1. Inventory](study-deck-patch-audit/study-deck-patch-audit-03-inventory.md) · 2026-11-04
- 04 · [2. Scores](study-deck-patch-audit/study-deck-patch-audit-04-scores.md) · 2026-11-04
- 05 · [3. Test plan](study-deck-patch-audit/study-deck-patch-audit-05-test-plan.md) · 2026-11-04
- 06 · [4. Notes](study-deck-patch-audit/study-deck-patch-audit-06-notes.md) · 2026-11-04
