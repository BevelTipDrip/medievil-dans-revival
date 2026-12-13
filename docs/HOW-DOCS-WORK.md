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

## State of the system (2026-12-13) and what is left

Done 2026-12-13 (the user's plan): the knowledge base on its own branch `kb` with full history; hooks surface cards
on reads and edits; every card in Obsidian's front matter form with a `digest:`; `check` is branch-aware and clean
(0 errors; notes for code that exists only on another branch); 37 contradictions between or inside cards settled
from code, git history and run logs; the 17 largest docs split into dated sections (`docs/<stem>/`), START-HERE
rewritten (old index in [docs-index.md](docs-index.md)); the live work-queue items are issue records with a
generated [queue.md](queue.md); `at` / `why` / `drift`; the `Card:` commit trailer with a warning hook; project
memory keeps rules and preferences; a GPU-profiling skill and a [tools catalog](tools-catalog.md).

Left:
- Obsidian: install it, open this folder as a vault (settings in `.obsidian/`), then the acceptance test on a copy
  (an edit in Properties or a Bases view changes only its line in `git diff`; a rename updates links; `check` passes)
  before real use; table / board views (Bases) after that.
- Coverage: 145 of 510 code commits on the local branches have no card (`check --list`); new commits carry `Card:`.
- Five doc sections are still over 40 KB (an H3 split): plan-frame-pacing 02 / 05 / 06, plan-stage-b-split 21,
  study-hdr 06.
- Issue records the issue agent flagged for the user to close or confirm (S1 boot crash, Grain Grinder obstacle,
  intro pan, old-hdr-branch rows, and others): see the 2026-12-13 session's list.
- The perf-diag report is silent while frame rows are on (card frame-rows): move it to rows.
