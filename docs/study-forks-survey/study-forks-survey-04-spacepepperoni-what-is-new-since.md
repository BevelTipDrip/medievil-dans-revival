Part of [study-forks-survey](../study-forks-survey.md) · section 04

## 3. spacepepperoni: what is new since our study

The study read `4ae7198` (2026-11-03). `main` is now `51b75d4`. The only new content is
[`ef5d3cf`](https://github.com/spacepepperoni/medievil_ps4_Linux/commit/ef5d3cf26eda46b3185163d7b643f52c983ccae2)
(their PR #9, 2026-11-05):
- What it changes: the Deck preset keeps `r.AmbientOcclusionLevels=-1` and `r.SSR.Quality=3` (Answer item 5).
- Their own issue #7, still open: after the Mausoleum fix (`4c63bf4`, already in the study), a user still sees purple
  reflections in the Hall of Heroes. The author suspects dust or fog [msg]. This is a place to check on our Deck runs.

Corrections to the study's credits [code]:
- **Commit authors**: 104 of the 122 commits are by "ngin <ngin@ngin.lan>", 11 by spacepepperoni, and **7 by Porticus**.
- **Porticus's seven** are `c758207` (curve injection) and the six runtime commits `029ee2a`, `ad7123c`, `def86f9`,
  `954df48`, `bb9841f`, `45390a5`. Those six are byte-identical to PR #57.
- **The six "reverted together, reapplied together" commits** (study 1.4) are Porticus's PR #57. The seventh revert
  of that day, `7f69812` (curve injection), was never re-applied.
- **Effect on `deck-lab`**: its commit messages for D1/D2/D4/D5 should also name Porticus and upstream PR #57.

No other spacepepperoni branch holds commits outside `main`.
