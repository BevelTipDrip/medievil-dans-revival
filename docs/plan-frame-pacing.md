# Plan: frame pacing (I2): stage B's waits and syscalls

Status: started 2026-10-18 (the user: "let's get moving on these performance fixes"). Parent:
[plan-roadmap.md](plan-roadmap.md); issue I2 in [plan-baseline-issues.md](plan-baseline-issues.md). Read
[gpu-threading-reference.md](gpu-threading-reference.md) before changing anything. Upstream PRs later (the user,
2026-10-18), structured per [pr-checklist.md](pr-checklist.md).

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Baseline (build `bc0e1d6`, race fix L5)](plan-frame-pacing/plan-frame-pacing-01-baseline.md) · 2026-10-18
- 02 · [Lead R: render-target readbacks (first)](plan-frame-pacing/plan-frame-pacing-02-lead-r-render-target-readbacks.md) · 2026-10-18
- 03 · [Lead C: texture-cache churn (second)](plan-frame-pacing/plan-frame-pacing-03-lead-c-texture-cache-churn.md) · 2026-10-18
- 04 · [Lead F: flip waits on stage B (third)](plan-frame-pacing/plan-frame-pacing-04-lead-f-flip-waits.md) · 2026-10-18
- 05 · [Stages (one change per launch, behind a switch defaulting to the old path)](plan-frame-pacing/plan-frame-pacing-05-stages.md) · 2026-10-26
- 06 · [CPU oscillation, waits and hitches: trace cpu-osc-1 (2026-10-25)](plan-frame-pacing/plan-frame-pacing-06-cpu-oscillation-waits-and-hitches.md) · 2026-10-30
