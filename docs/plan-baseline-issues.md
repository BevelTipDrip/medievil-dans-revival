# Plan: baseline issues to fix before any enhancement (menus, frame pacing)

Status: found in the first run 2026-10-18, nothing changed. Parent: [plan-roadmap.md](plan-roadmap.md).
**The user's order (2026-10-18): these come before DLSS / FG / any other enhancement.**

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Run 1 (2026-10-18 01:42-02:07, the user)](plan-baseline-issues/plan-baseline-issues-01-run-1.md) · 2026-11-08
- 02 · [I1. Menu navigation stops part-way](plan-baseline-issues/plan-baseline-issues-02-i1-menu-navigation-stops-part.md) · 2026-11-08
- 03 · [I2. Frame times: oscillating 50 ↔ 120+ FPS, GPU not saturated](plan-baseline-issues/plan-baseline-issues-03-i2-frame-times-oscillating-50.md) · 2026-11-08
- 04 · [Run 2 (2026-10-18 ~02:22-02:26, the user): crash while loading into a level](plan-baseline-issues/plan-baseline-issues-04-run-2.md) · 2026-11-08
- 05 · [Run 3 (2026-10-18 ~02:36-02:42, the user, from the launcher)](plan-baseline-issues/plan-baseline-issues-05-run-3.md) · 2026-11-08
- 06 · [H1. Freeze on the last frame (run i2-profile-4k, 2026-10-18 03:35-03:37)](plan-baseline-issues/plan-baseline-issues-06-h1-freeze-on-the-last.md) · 2026-11-08
- 07 · [Run i2-profile-4k-2 (2026-10-18 03:47-03:52): C1 again, first profile](plan-baseline-issues/plan-baseline-issues-07-run-i2-profile-4k-2.md) · 2026-11-08
- 08 · [H1 + C1: one cause? (2026-10-18)](plan-baseline-issues/plan-baseline-issues-08-h1-c1-one-cause.md) · 2026-11-08
- 09 · [C1 next: catch it when it happens](plan-baseline-issues/plan-baseline-issues-09-c1-next-catch-it-when.md) · 2026-11-08
- 10 · [S1. Silent exit with code 5 at startup (2026-10-18 12:53, once)](plan-baseline-issues/plan-baseline-issues-10-s1-silent-exit-with-code.md) · 2026-11-17
- 11 · [V2. Fire / torches broken, more box shadows (the user, 2026-10-18, run `perfdiag-heavy`)](plan-baseline-issues/plan-baseline-issues-11-v2-fire-torches-broken-more.md) · 2026-11-08
- 12 · [V1. Shadows sometimes drawn as a big box (the user, 2026-10-18)](plan-baseline-issues/plan-baseline-issues-12-v1-shadows-sometimes-drawn.md) · 2026-11-08
- 13 · [V3. Effects: wrong blending, misplaced, missing at an angle (the user, 2026-10-31, play session on `3cea271`)](plan-baseline-issues/plan-baseline-issues-13-v3-effects-wrong-blending-misplaced.md) · 2026-11-08
- 14 · [Tests (one change per launch, the user's go each time)](plan-baseline-issues/plan-baseline-issues-14-tests.md) · 2026-11-08
