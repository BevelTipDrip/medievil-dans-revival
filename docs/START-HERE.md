# START HERE: MediEvil port work

Rewritten 2026-12-13: it points, it does not restate. Paths are relative to the knowledge base
`C:\Users\Ty\MediEvil\kb\` (branch `kb`); the code: `C:\Users\Ty\MediEvil\medievil_2019_pc_port\`.

## Read in this order

1. [HOW-DOCS-WORK.md](HOW-DOCS-WORK.md): where each kind of knowledge lives, which source wins, the writing rules.
2. This page, then the open issue records (`issues/`) and the work queue's current order.
3. Before editing code: `py -3.14 C:/Users/Ty/MediEvil/kb/tools/patchmap.py file <path>`, the cards it names
   (Invariants, History and pitfalls), and [LANDMINES.md](../patches/LANDMINES.md) before trusting an old A/B.
4. Before building, launching or measuring: [building-and-tools.md](building-and-tools.md) and the matching skill.

## Where things are

| What | Where |
|---|---|
| Cards, one per code change | `patches/<area>/<id>.md`; [INDEX.md](../patches/INDEX.md), [TESTS.md](../patches/TESTS.md) |
| Issue records, one per investigation | `issues/<id>.md` |
| Work queue, the user's order | [plan-work-queue.md](plan-work-queue.md) |
| Plans, studies, reviews (logs) | `docs/`, listed in [docs-index.md](docs-index.md); large ones split into `docs/<doc>/` |
| Build, run, measure | [building-and-tools.md](building-and-tools.md); skills in the code repo's `.claude/skills/` |
| Tools | [tools-catalog.md](tools-catalog.md) (the code repo's `research/tools/`); `tools/` here |
| Run data | `docs/data/`; captures and traces under `D:\MediEvil-archive` |

## Current state (pointers; the records hold the detail)

- 2026-12-13: work on branch `gpu-profiling` ([plan-gpu-profiling.md](plan-gpu-profiling.md)); `deck-lab` is the
  default and release branch; `kb` holds this knowledge base.
- 2026-12-13: open, first in the queue: [graveyard-static-jitter](../issues/graveyard-static-jitter.md).
- Everything else, in order: [plan-work-queue.md](plan-work-queue.md) "Current order". On or off by default: the
  cards' `default_windows` / `default_deck`.

## Working rules (the user's)

- Every game launch needs the user's explicit go for that launch (preparing a build is not a go). One change per
  launch.
- Commit at each tested milestone; ask before every push and every tag. Never push to `upstream`.
- Status words: found / confirmed / fix built `<commit>` / run / verified (the user confirmed it in game); never
  "fixed".
- Propose each fix before coding it. Never roll back or delete the user's work without asking.
- Every code change gets a card or a card update; mark overturned statements (HOW-DOCS-WORK).
- `C:\Users\Ty\MGS2-Lab` is read only. `bloodborne_pc\` (GPL-2.0) may be ported from, its hash in the commit.

## Knowledge-base hooks

Claude Code hooks (`C:\Users\Ty\MediEvil\.claude\settings.json`) show the cards that cover a code file when it is
read, and decline the first edit of a function that cards cover once, with their notes: repeat the edit to apply it.
Cards without the right `files:` / `symbols:` are invisible to them. Details and the off switch: HOW-DOCS-WORK.
