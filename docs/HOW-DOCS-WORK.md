# How the project's documentation works

The source of truth for where knowledge lives and which source wins when two disagree. Short on purpose; update it
whenever the system changes. State: 2026-12-13 (pilot hooks on; the knowledge base on its own branch, steps 0-1 of the
plan below).

**Where it is:** branch `kb` of the repo, checked out once at `C:\Users\Ty\MediEvil\kb\` (`patches/`, `docs/`, `tools/`;
history since the first doc kept). Every code branch and worktree reads this one copy; on the code branches
`research/patches` and `research/docs` are stubs pointing here (frozen 2026-12-13), `research/tools/patchmap.py` runs
this `tools/patchmap.py` against that checkout, and run logs go to `docs/data/`. Edit and commit knowledge here, code
on the code branches. Paths below are relative to `C:\Users\Ty\MediEvil\kb\`.

## Where each kind of knowledge lives

| What | Where | Canonical for |
|---|---|---|
| Patch / feature / diagnostic cards | `patches/<area>/<id>.md`, one per change (260) | what a piece of code does, what must stay true (Invariants), what was tried and rejected (History and pitfalls), its switches and defaults |
| Card index, tests index | `patches/INDEX.md`, `TESTS.md` (generated: `patchmap.py index`) | finding a card by name, status, switch, test ID |
| Landmines | `patches/LANDMINES.md` (hand-written, numbered) | past measurements and A/Bs that may be wrong; read before trusting an old result |
| Issue records, work queue | `issues/<id>.md` (one per live item: Now, Ruled out, Evidence, Timeline; `order` = the user's order), `docs/queue.md` (generated: `patchmap.py queue`); `docs/plan-work-queue.md` is the queue's history before 2026-12-13 | what is next and in which order (the user's order); where an investigation stands |
| Plans, studies, reviews | `docs/plan-*.md`, `study-*.md`, `review-*.md` | the narrative and the evidence behind a decision; written as logs, so an early statement can be overturned further down |
| Build, run and tool usage | `docs/building-and-tools.md`, `docs/tools-catalog.md` (one line per script in the code repo's `research/tools/`: what it does, main usage), the project skills in the code repo's `.claude/skills/` (build-ab, frame-jitter-capture, gpu-profiling, hang-crash-capture, native-diagnostics, renderdoc-replay) | how to build, launch, measure and capture |
| Tools | `tools/patchmap.py`, `tools/issue2card.py` here; the analysis tools in the code repo's `research/tools/` (etw_*, flip_*, frame_rows, renderdoc/) | each tool's usage is in its docstring (`py -3.14 <tool> --help` or the file head) |
| Run data | `docs/data/` (small logs), the code repo's `research-data/` and `D:\MediEvil-archive` (captures, traces, exports) | raw evidence |
| Agent memory | `C:\Users\Ty\.claude\projects\c--Users-Ty-MediEvil\memory\` | the user's rules and preferences for how to work; not project facts |
| Entry point | `docs/START-HERE.md` | reading order (being rewritten: parts are stale) |

When sources disagree: a card's dated History beats a plan or study paragraph; the work queue beats older plans on
order; the code beats every document (and the document is then corrected). Never repeat a claim about history from
memory or a summary: look it up (`patchmap.py show <id>`) and cite the card.

## How an agent gets the right context (hooks, 2026-12-13)

Claude Code hooks in `C:\Users\Ty\MediEvil\.claude\settings.json` run `tools/kb_hook.py` from this knowledge base
(fail-open; log and caches in `%LOCALAPPDATA%\medievil-kb\`; off: a file named `off` there, or `KB_HOOK_OFF=1`):

- **Session start / after a compaction:** a short note that the hooks are on; the "already shown" set is reset.
- **Reading a code file:** once per session, a summary of the cards that cover it with their `digest:` lines (live
  ones, rejected / reverted ones to read before retrying, landmines); for a partial read, the cards of each function
  in the range.
- **The first edit of a function that cards cover:** declined once with those cards' notes (header, digest, the
  invariants that name the function, landmines, rejected attempts). Repeating the identical edit goes through. A
  hook's text before an edit only reaches the model after the edit ran, so declining once is how the notes arrive in
  time. `patchmap.py at <file>:<line|symbol>` prints the same note on demand.

The mapping is the card front matter (`files:` and `symbols:`) plus a function indexer (C/C++ braces, Python `ast`)
in `tools/kbindex.py`. Cards that do not list a file or name its functions are invisible to it: keep `files:` and
`symbols:` right.

## Rules for writing

- **One canonical place per fact.** A card for a code change; the work queue for order; a study for evidence. Other
  places link to it instead of restating it.
- **History is dated and uses the status words** found / confirmed / fix built / run / verified (never "fixed").
  When a later result overturns an entry, mark the old one `(overturned <date>: <where>)`; never leave it standing.
- **Every code change gets a card or a card update** (files, symbols, switches, commits, an Invariants line, the
  `digest:` if the one thing to know changed), and its commit message ends with a `Card: <id>` (or
  `Card: none (<reason>)`) trailer; the code repo's commit-msg hook warns when it is missing. Diagnostics follow the in-memory model: per-frame rows written at exit (`gow3_frame_rows.h`), no periodic log lines.
- **Ask, then record:** a decision the user makes goes into the card or the queue with the date.

## Looking things up

`py -3.14 C:/Users/Ty/MediEvil/kb/tools/patchmap.py` (or `research/tools/patchmap.py` from a code checkout) with:
`file <path>` (cards on a file), `at <file>:<line|symbol>` (the notes for that spot), `why <file>:<line>` (blame ->
commit -> card -> its history), `show <id>`, `find <text>` (card titles and bodies), `switch <NAME>`,
`commit <hash>`, `test <id>`, `doc <file.md>` (a doc's outline with anchors), `drift` (cards whose functions changed
since the card), `check` (validate cards against the code on every local branch). Tool list: `tools/README.md`; the
code repo's analysis tools: [tools-catalog.md](tools-catalog.md).

## Known problems (audit 2026-12-12) and the plan

Known: docs and cards differ per git branch; `patchmap.py check` only checks `lab` / `deck-lab` commits and is never
clean (31 errors, some false); most commits since late November have no card; several docs are too large for one
read (plan-frame-pacing, plan-linux-deck, plan-work-queue); START-HERE and some memory files are stale; the map fog
wedge ("exploded vertex") history is split over five places.

Plan (proposal accepted 2026-12-13): 0 pilot hooks (done) -> 1 the knowledge base on its own branch `kb` (done
2026-12-13; origin as its own branch, each push with the user's go) -> 2 a `kb` tool
(build, branch-aware check, `at <file:line>`, `why <file:line>`, drift; a `Card: <id>` commit trailer) -> 3 a card
pass (one-line `digest:` per card, invariants tagged with the functions they guard, dated history) -> 4 one issue
record per investigation (`issues/<id>.md`: Now / Ruled out / Timeline; the work queue generated from them) -> 5
large docs split into dated sections, START-HERE rewritten -> 6 memory keeps rules only. UI (the user, 2026-12-13):
Obsidian on this folder, after the cards' front matter is converted to Obsidian's YAML form (file name = id, links as
`"[[id]]"`) and an acceptance test on a copy (an edit changes only its line in `git diff`).
