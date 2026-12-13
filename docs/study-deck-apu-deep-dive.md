# Study: the Deck's APU and Linux platform, in depth, for stage B

Status: research only, 2026-11-04, branch `deck-lab`. Nothing built, launched or committed; no SSH. Parent:
[plan-linux-deck.md](plan-linux-deck.md). This page goes deeper than
[study-deck-platform-optimization.md](study-deck-platform-optimization.md) (called "the platform study" below; its items
M0-M4, R1-R6, P0-P6, G1-G5 and B1-B5 are not repeated, only qualified). Companions:
[study-stage-b-per-draw.md](study-stage-b-per-draw.md) (C1-C11),
[study-deck-other-threads.md](study-deck-other-threads.md), [study-fence-waits.md](study-fence-waits.md),
[study-vrr-present-pacing.md](study-vrr-present-pacing.md).

Marks: **[code]** read in this tree. **[log]** a number from `data/` or plan-linux-deck.md. **[web]** a source in the
Sources list (date given where it matters). **[inferred]** reasoning or estimate, not measured. Nothing here is
"verified" in the project's sense.

The yardstick (plan-linux-deck.md, E1 and run 3): graveyard heavy view, ~65 FPS, stage B (`gow3:DrawRec`) 91% busy,
~1,400 draws a frame, ~8.5 us a draw, every part 4-5x the PC's. CPU and GPU share one power budget. The GPU runs
800-1200 MHz on auto clocks and is ~90% busy. A pinned 1600 MHz GPU clock held the CPU at ~2 GHz.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Answer](study-deck-apu-deep-dive/study-deck-apu-deep-dive-01-answer.md) · 2026-11-04
- 02 · [1. The core and memory, seen from stage B](study-deck-apu-deep-dive/study-deck-apu-deep-dive-02-the-core-and-memory-seen.md) · 2026-11-04
- 03 · [2. Power and clocks](study-deck-apu-deep-dive/study-deck-apu-deep-dive-03-power-and-clocks.md) · 2026-11-04
- 04 · [3. Frame pacing on the Deck](study-deck-apu-deep-dive/study-deck-apu-deep-dive-04-frame-pacing-on-the-deck.md) · 2026-11-04
- 05 · [4. Linux specifics a user process can use](study-deck-apu-deep-dive/study-deck-apu-deep-dive-05-linux-specifics-a-user-process.md) · 2026-11-04
- 06 · [5. Ranked actions](study-deck-apu-deep-dive/study-deck-apu-deep-dive-06-ranked-actions.md) · 2026-11-04
- 07 · [6. Where this qualifies the platform study and the plan](study-deck-apu-deep-dive/study-deck-apu-deep-dive-07-where-this-qualifies-the-platform.md) · 2026-11-04
- 08 · [Sources](study-deck-apu-deep-dive/study-deck-apu-deep-dive-08-sources.md) · 2026-11-04
