# Knowledge-base tools

Run with `py -3.14 C:/Users/Ty/MediEvil/kb/tools/<tool>` (standard library only). Cards and docs are read here
(`KB_DIR` overrides); the code (git facts, code sites, blame) from `KB_CODE_ROOT`, default
`C:\Users\Ty\MediEvil\medievil_2019_pc_port`. Each tool's usage is in its docstring (`--help` or the file head).

## patchmap.py: cards, lookups, checks

| Command | What it does |
|---|---|
| `facts` | recompute `patches/_facts/` from git (commits on every local branch but main / kb / worktree-*), the code (switches: quoted names in the code, plain words in build.sh / CMakeLists.txt / *.ps1 / *.sh / run.py as origin `build`) and the docs |
| `index` | rebuild `patches/INDEX.md` and `TESTS.md` |
| `check [area] [--list]` | validate the cards: front matter parses (kbfm), `id` = file name, known area / status / defaults, sections, link values (depends_on, conflicts_with, supersedes, related, superseded_by) name existing cards, `digest` at most 160 characters (WARN when an active / diagnostic / rejected card has none), commits, files, symbols, switches, docs and anchors exist. Branch-aware: a file / symbol / switch missing on the checkout's branch but present on another local branch is a NOTE (`only on <branch>`), not an ERROR. Coverage: code commits on every local branch but main, kb, worktree-*; a commit is carded when a card lists it in `commits:` or its message has a `Card: <id>` line (`Card: none (<reason>)` counts as decided). `--list` names the uncovered commits and switches |
| `queue` | write `docs/queue.md` (generated) from the issue records `issues/*.md`: grouped by state (in progress, open, queued, parked), sorted by `order`, then priority (high, medium, none, low), then the newest `updated`; one line each. `check` also validates the issue records: front matter parses, `kind: issue`, `id` = file name and not a card id, `state` one of in progress / open / queued / parked / done / dropped, priority, integer `order`, dates, `cards:` targets and `docs:` exist |
| `file <path>` | cards on a file (with invariants), commits touching it without a card |
| `switch <name>` | a `GOW3_*` / ini key / toggle: its code sites and cards |
| `commit <hash>` | the commit and its cards (`commits:` lists and its `Card:` line) |
| `test <id>` | where a test ID is written up |
| `show <id>` / `find <text>` / `area <area>` / `doc <file.md>` | print a card / search cards / an area's cards / a doc's outline with anchors |
| `at <file>:<line\|symbol>` | what the edit hook shows before an edit there: the enclosing function, the cards naming it with their digest, the invariants naming it, landmines, rejected attempts. `at <file>` alone: what reading the file shows |
| `why <file>:<line>` | git blame (whitespace ignored) -> the commit -> the cards listing it or named by its `Card:` line -> their digest and the History lines mentioning the commit; with no card, the cards naming the enclosing function |
| `drift [--top N] [--all-commits]` | cards whose functions (their `symbols:` the function indexer finds in their `files:`) changed in the code after the card did: commits on HEAD's first-parent history (whitespace-only changes ignored) after the card's last knowledge-base commit, or its `checked:` date if later. Commits touching more than 50 cards (format passes) are not counted as a card change unless `--all-commits`. Top 30, most commits first |

## The hook and the shared index

- `kb_hook.py`: the Claude Code hook (SessionStart, PostToolUse Read, PreToolUse Edit / Write / MultiEdit). Reading a
  code file adds a one-time summary of its cards with their digests; the first edit of a carded function in a
  session is declined once with the cards' notes, the identical repeat goes through. Fail-open; state, caches and
  `hook.log` in `%LOCALAPPDATA%\medievil-kb\`; off: `KB_HOOK_OFF=1` or a file named `off` there. Configured in
  `C:\Users\Ty\MediEvil\.claude\settings.json`.
- `kbindex.py`: what the hook and `patchmap.py at` share: the card index (by file and symbol, cached), the function
  indexer (C/C++ brace matching, Python `ast`), the read summary and edit notes, `Card:` line parsing.
- `kbfm.py`: the front matter reader / writer (Obsidian's YAML form; also reads the old one-line lists).

## Commit trailer check

- `git-hooks/commit-msg` + `git-hooks/commit_msg_check.py`: for a commit touching `src/`, `gpu/` (not
  `gpu/third_party/`), `scripts/`, `launcher/` or `run.py`, a WARNING (never a block) when the message's trailer
  block has no `Card: <id>` / `Card: none (<reason>)` line or names an unknown card. Off for one commit:
  `KB_COMMIT_MSG_OFF=1`.
- `install-git-hooks.py`: installs it into the code repo's common git dir (all worktrees share it); never
  overwrites a commit-msg hook that is not ours; `--dry-run`, `--uninstall`, `--code-root PATH`.

## Other

- `issue2card.py`: GitHub issues into the work queue (`docs/plan-work-queue.md`).
- `test_kbtools.py`: tests for all of the above, in temporary folders (`py -3.14 tools/test_kbtools.py`).

Analysis tools that run with the code (etw_*, flip_*, frame_rows, renderdoc/, run-game.ps1, capture-session.ps1, ...)
stay in `research/tools/` on the code branches; their history before 2026-12-13 is also in this branch's log.
