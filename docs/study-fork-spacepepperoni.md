# Study: spacepepperoni's Linux / Steam Deck fork, and what `lab` should take from it

Status: study, 2026-11-03. Read only: nothing was built, launched, committed or pushed in either repo. Parent:
[START-HERE.md](START-HERE.md). Related: [plan-linux-deck.md](plan-linux-deck.md) (our Deck plan, Proton run 1),
[fix-inventory.md](fix-inventory.md), [study-glyphs.md](study-glyphs.md), `data/deck-proton-1.log`.

Repos read:
- Theirs: `C:\Users\Ty\MediEvil\forks\medievil_ps4_Linux`, `origin/main` = `4ae7198` (2026-11-03), 120 commits past
  upstream 1.3.8 (`424f3ea8`). The whole diff is 53 files, +3,797 / -424. The author's commit messages say "Linux fork",
  and many changes come "from the Uncharted Linux fork" (hashes such as `824a5c0` and `3f7be65` are that fork's).
- Ours: `lab` = `5d82812`.

Both repos are GPL-2.0-or-later, so code can be ported. The commit message must name their commit hash, and the
Uncharted hash where they give one.

Marks:
- **[code]**: read in the code (theirs at `4ae7198`, ours at `5d82812`).
- **[msg]**: from their commit message. Those are their measurements, on their Deck or on "pyro", which their
  messages call "the Deck's APU" (`d0884ba`, `433cd1a`).
- **[inferred]**: reasoning, not checked.

Nothing here is verified in game in the project's sense.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Summary](study-fork-spacepepperoni/study-fork-spacepepperoni-01-summary.md) · 2026-11-03
- 02 · [1. Every commit, with a verdict](study-fork-spacepepperoni/study-fork-spacepepperoni-02-every-commit-with-a-verdict.md) · 2026-11-03
- 03 · [2. Steam Deck performance](study-fork-spacepepperoni/study-fork-spacepepperoni-03-steam-deck-performance.md) · 2026-11-03
- 04 · [3. Presentation under gamescope / Proton](study-fork-spacepepperoni/study-fork-spacepepperoni-04-presentation-under-gamescope-proton.md) · 2026-11-03
- 05 · [4. Button prompts (`caa9708`)](study-fork-spacepepperoni/study-fork-spacepepperoni-05-button-prompts.md) · 2026-11-03
- 06 · [5. Recommended port order (smallest risk first)](study-fork-spacepepperoni/study-fork-spacepepperoni-06-recommended-port-order.md) · 2026-11-03
- 07 · [Open questions](study-fork-spacepepperoni/study-fork-spacepepperoni-07-open-questions.md) · 2026-11-03
