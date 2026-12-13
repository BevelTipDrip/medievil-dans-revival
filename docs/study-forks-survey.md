# Study: every fork of the upstream port, and what `lab` / `deck-lab` should take from them

Status: study, 2026-11-05. Read only: nothing was built, launched, committed or pushed. No GitHub write of any kind
(no comment, star, issue or PR). Parent: [START-HERE.md](START-HERE.md). Related:
[study-fork-spacepepperoni.md](study-fork-spacepepperoni.md) (one fork in depth; not redone here),
[plan-linux-deck.md](plan-linux-deck.md), [plan-ue4-motion-vectors.md](plan-ue4-motion-vectors.md),
[plan-fsr-frame-generation.md](plan-fsr-frame-generation.md), [study-glyphs.md](study-glyphs.md),
[study-wwise-stereo-mix.md](study-wwise-stereo-mix.md).

How it was read:
- `gh api` (forks, forks of forks, branches, releases), `gh pr list/view`, `gh issue list/view` on upstream, all
  read-only.
- One scratch clone of upstream with every fork fetched as a remote, outside this repo:
  `C:\Users\Ty\AppData\Local\Temp\claude\c--Users-Ty-MediEvil\78f7734e-4522-4580-95d1-94046d666589\scratchpad\forks-survey\repo`.
  PR and issue texts are dumped beside it in `gh\`. Nothing of theirs was run or built.
- Ours: `lab` = `63b0c76`, `deck-lab` = `e57dd80`, read with `git show` / `git grep` / `git log --grep`.

Marks:
- **[code]**: read in the code (theirs at the commit named, ours on `lab` / `deck-lab`).
- **[msg]**: their commit message or PR text. Their measurements, on their hardware.
- **[log]**: a line from one of our logs in `data/`.
- **[inferred]**: reasoning, not checked.

Nothing here is verified in game in the project's sense.

Licence: upstream and every fork are GPL-2.0(-or-later). Code can be ported with the author named and the commit hash
in our commit message.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Answer](study-forks-survey/study-forks-survey-01-answer.md) · 2026-11-05
- 02 · [1. All forks](study-forks-survey/study-forks-survey-02-all-forks.md) · 2026-11-30
- 03 · [2. Porticus](study-forks-survey/study-forks-survey-03-porticus.md) · 2026-11-05
- 04 · [3. spacepepperoni: what is new since our study](study-forks-survey/study-forks-survey-04-spacepepperoni-what-is-new-since.md) · 2026-11-05
- 05 · [4. dvilelaf (PRs #68, #69, #70)](study-forks-survey/study-forks-survey-05-dvilelaf.md) · 2026-11-05
- 06 · [5. TheRhysWyrill: Linux AppImage CI](study-forks-survey/study-forks-survey-06-therhyswyrill-linux-appimage-ci.md) · 2026-11-05
- 07 · [6. nydal91: depth bias and shadow-flicker tests](study-forks-survey/study-forks-survey-07-nydal91-depth-bias-and-shadow.md) · 2026-11-05
- 08 · [7. Upstream issues that touch fork work](study-forks-survey/study-forks-survey-08-upstream-issues-that-touch-fork.md) · 2026-11-05
- 09 · [8. spacepepperoni's merged PRs, reviewed one by one](study-forks-survey/study-forks-survey-09-spacepepperonis-merged-prs-reviewed-one.md) · 2026-11-05
- 10 · [9. Worth porting: shortlist](study-forks-survey/study-forks-survey-10-worth-porting-shortlist.md) · 2026-11-05
- 11 · [Unverified / open](study-forks-survey/study-forks-survey-11-unverified-open.md) · 2026-11-05
