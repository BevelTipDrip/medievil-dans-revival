# Fix inventory: what this port fixed and how to take it (2026-11-02)

Parent: [START-HERE.md](START-HERE.md). Evidence per fix: [plan-frame-pacing.md](plan-frame-pacing.md) (T-* of
2026-10-18/19, N-1 to N-32), [plan-stage-b-split.md](plan-stage-b-split.md) (T-W*, T-HZ*, T-S1a-c, T-Z*, T-P1-5,
T-M1-3, T-L*, T-V120*, T-P120, T-P960, T-F1-27, T-R1-3), [plan-baseline-issues.md](plan-baseline-issues.md),
[plan-0102.md](plan-0102.md) (T-0102-*); background: [study-frame-cost-2026-10-29.md](study-frame-cost-2026-10-29.md),
[study-upstream-commits.md](study-upstream-commits.md), [study-live-switches.md](study-live-switches.md); PR plan:
[patches-and-pr-proposal.md](patches-and-pr-proposal.md). Covers `lab` up to 2026-11-02 (`8187eb0`).

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [For other ports: how to read this](fix-inventory/fix-inventory-01-for-other-ports-how.md) · 2026-11-04
- 02 · [1. GPU sync, barriers and render-pass breaks](fix-inventory/fix-inventory-02-gpu-sync-barriers-and-render.md) · 2026-11-07
- 03 · [2. Draw translation cost (stage B, per draw)](fix-inventory/fix-inventory-03-draw-translation-cost.md) · 2026-11-03
- 04 · [3. Memory sync, uploads and readbacks](fix-inventory/fix-inventory-04-memory-sync-uploads-and-readbacks.md) · 2026-11-03
- 05 · [4. Runtime (loader, HLE, guest memory)](fix-inventory/fix-inventory-05-runtime.md) · 2026-11-03
- 06 · [5. Correctness and stability](fix-inventory/fix-inventory-06-correctness-and-stability.md) · 2026-11-03
- 07 · [6. Frame pacing and present](fix-inventory/fix-inventory-07-frame-pacing-and-present.md) · 2026-11-03
- 08 · [7. MediEvil-specific (UE4 config, eboot patches, hooks)](fix-inventory/fix-inventory-08-medievil-specific.md) · 2026-11-05
- 09 · [8. Derived and inherited](fix-inventory/fix-inventory-09-derived-and-inherited.md) · 2026-11-03
- 10 · [9. Diagnostics worth taking](fix-inventory/fix-inventory-10-diagnostics-worth-taking.md) · 2026-11-03
- 11 · [10. Tried and dropped](fix-inventory/fix-inventory-11-tried-and-dropped.md) · 2026-11-03
- 12 · [Caveats in the evidence](fix-inventory/fix-inventory-12-caveats-in-the-evidence.md) · 2026-11-03
