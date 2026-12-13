# Study: Bloodborne 0.7's "one memory model", and what ports to `deck-lab`

Status: study, 2026-11-03. Read only: nothing built, launched or committed. Branch read: `deck-lab` at `3efee7a` (gate 2
stats committed, not yet run). Parent: [design-u5-deck-memory.md](design-u5-deck-memory.md) (U5 draft; this page lists
the changes it needs, section 4, without editing it). Related: [study-fence-waits.md](study-fence-waits.md),
[plan-linux-deck.md](plan-linux-deck.md) (Deck facts, runs 1-6, "U5 gate 1"), [study-guest-memory-direct.md](study-guest-memory-direct.md)
(Bloodborne 0.5, now outdated), [fix-inventory.md](fix-inventory.md).

**Bloodborne refs.** `bloodborne_pc` `origin/master` = `0fc2921` (0.7, 2026-10-29), read with `git show`; the working
tree (0.51, `3c57da4`) was not touched. `path:line` without a commit means `@0fc2921`. 0.6 = `8185b88`, 0.6-pre1 =
`72e5c8c`. Their docs are partly Russian; quotes below are translated.

Marks: **[code]** read in their code at `0fc2921` or ours at `3efee7a`. **[doc-m]** a number their docs report from a
run (measured by them, not by us). **[doc-c]** a claim in their docs or code comments without a number or log.
**[inferred]** my reasoning. Nothing here is verified in our game.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Answer](study-bloodborne-07-memory/study-bloodborne-07-memory-01-answer.md) · 2026-11-03
- 02 · [1. 0.7's memory model, piece by piece](study-bloodborne-07-memory/study-bloodborne-07-memory-02-07s-memory-model-piece.md) · 2026-11-03
- 03 · [2. Their measured results](study-bloodborne-07-memory/study-bloodborne-07-memory-03-their-measured-results.md) · 2026-11-03
- 04 · [3. Port map for MediEvil (`deck-lab`)](study-bloodborne-07-memory/study-bloodborne-07-memory-04-port-map-for-medievil.md) · 2026-11-03
- 05 · [4. Where 0.7 contradicts or improves design-u5-deck-memory.md (changes to make there)](study-bloodborne-07-memory/study-bloodborne-07-memory-05-where-07-contradicts-or-improves.md) · 2026-11-03
- 06 · [5. Recommended port order on `deck-lab`](study-bloodborne-07-memory/study-bloodborne-07-memory-06-recommended-port-order-on-deck.md) · 2026-11-03
- 07 · [Open questions](study-bloodborne-07-memory/study-bloodborne-07-memory-07-open-questions.md) · 2026-11-03
