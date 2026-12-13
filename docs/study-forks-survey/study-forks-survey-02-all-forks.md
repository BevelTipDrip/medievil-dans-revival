Part of [study-forks-survey](../study-forks-survey.md) · section 02

## 1. All forks

The API reports `forks_count = 8`; the fork list returns 7 (ours included). The eighth may be private or deleted
(**unverified**). One fork of a fork exists (RottingSoul, from Porticus). A repository search for "medievil" found
no other related fork. Upstream's latest is 1.3.8 = `424f3ea` (2026-10-30).

| Fork | Default branch (tip) | Based on | Unique commits (not in upstream main) | Last push | What |
|---|---|---|---|---|---|
| [spacepepperoni/medievil_ps4_Linux](https://github.com/spacepepperoni/medievil_ps4_Linux) | `main` `51b75d4` | 1.3.8, 0 behind | 122 (11 branches, all in `main`) | 2026-11-05 | Linux / Steam Deck fork; studied in [study-fork-spacepepperoni.md](../study-fork-spacepepperoni.md) at `4ae7198`. **New since: `ef5d3cf`** (+ merge `51b75d4`) |
| [Porticus/medievil_2019_pc_port](https://github.com/Porticus/medievil_2019_pc_port) | `main` `d4c9cf4` (= upstream 1.3.5, 0 unique) | 1.3.5-1.3.8 per branch | 16 across 8 branches | 2026-10-29 | The most active contributor upstream: PRs #26, #28, #29 merged; #31, #52, #57, #61, #64 open; `trophies` unsent |
| [dvilelaf/medievil_2019_pc_port](https://github.com/dvilelaf/medievil_2019_pc_port) | `main` `424f3ea` (0 unique) | 1.3.8 | 3 (one per PR branch) | 2026-11-01 | PRs #68, #69, #70 (open) |
| [TheRhysWyrill/medievil_2019_pc_port-linux](https://github.com/TheRhysWyrill/medievil_2019_pc_port-linux) | `main` `fc3d30f` | 1.3.8, 0 behind | 5 (3 versions of one change + 2 merges) | 2026-11-01 | Linux AppImage CI and smoke test; no PR |
| [nydal91/medievil_2019_pc_port](https://github.com/nydal91/medievil_2019_pc_port) | `main` `d0e1a2a` (0 unique) | 1.3.3 | 3 on `depth-bias-shadow-tests` | 2026-10-23 | Author of upstream #13 (Linux build, merged); pre-release "linux-0.1" (2026-10-18) |
| [prima1403/medievil_2019_pc_port](https://github.com/prima1403/medievil_2019_pc_port) | `main` `d4c9cf4` | 1.3.5 | 0 | 2026-10-19 | Untouched copy |
| [RottingSoul/medievil_2019_pc_port](https://github.com/RottingSoul/medievil_2019_pc_port) (fork of Porticus) | `main` `d4c9cf4` | 1.3.5 | 0 (4 branches, all merged upstream) | 2026-10-20 | Untouched copy |
| BevelTipDrip/medievil-dans-revival | — | — | — | — | Ours, excluded |

Upstream PRs from forks: #13 (nydal91, merged), #26, #28, #29 (Porticus, merged), #31, #52, #57 (#56 closed as
its duplicate), #61, #64 (Porticus, open), #68, #69, #70 (dvilelaf, open). The open ones have no maintainer comments,
except #31.
