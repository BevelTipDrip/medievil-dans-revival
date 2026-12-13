# Patch map

One card per patch: what it does, the code it changes, its switches and defaults, **what must stay true for
it to work (invariants)**, how it interacts with other patches, the evidence, and what went wrong before.
Rejected and reverted attempts have cards too, so nobody tries them again without knowing why they failed.

## Use it before touching code

Run from the knowledge base (`C:\Users\Ty\MediEvil\kb`; from a code checkout, `research/tools/patchmap.py` runs it
against that checkout). The hooks show the same notes automatically when code is read or edited
(docs/HOW-DOCS-WORK.md).

```
py -3.14 tools/patchmap.py at src/runtime_memory.c:1234  # the notes for that spot (what the edit hook shows)
py -3.14 tools/patchmap.py why src/runtime_memory.c:1234 # blame -> commit -> card -> its history
py -3.14 tools/patchmap.py file src/runtime_memory.c     # every patch in a file, with its invariants
py -3.14 tools/patchmap.py switch GOW3_POOL_KEEP_PAGES   # its patch, default and code sites
py -3.14 tools/patchmap.py commit 7246f88                # the patch a commit belongs to
py -3.14 tools/patchmap.py test T-F6                     # where a test run is written up
py -3.14 tools/patchmap.py find "kept views"             # search the cards
py -3.14 tools/patchmap.py doc plan-linux-deck.md        # a doc's outline with anchors
```

[INDEX.md](INDEX.md) lists every card on one line; [TESTS.md](TESTS.md) every test ID and its write-up. Both are
generated (`patchmap.py index`), so do not edit them.

## Keep it true

After a session that changes code: write or update the card (same commit as the code, or right after), then

```
py -3.14 tools/patchmap.py facts    # recompute _facts/ from git, the code and the docs
py -3.14 tools/patchmap.py check    # errors, plus code commits and switches no card covers
py -3.14 tools/patchmap.py index    # rebuild INDEX.md and TESTS.md
py -3.14 tools/patchmap.py queue    # rebuild docs/queue.md from the issue records
```

Code commits end with a `Card: <id>` trailer (or `Card: none (<reason>)`); the code repo's commit-msg hook warns
when it is missing (`tools/install-git-hooks.py`).

`check` fails on a card naming a file, symbol, switch, commit, doc or anchor that does not exist on any local
branch (code only on another branch is a note), a card referring to an unknown card, front matter that does not
parse, an `id` that differs from the file name, or a `digest` over 160 characters; it also checks the issue
records. `check --list` prints the uncovered commits and switches.
`_facts/` is generated: `commits.tsv` (every commit since `upstream/main` on the local branches, its kind,
branch and files), `switches.tsv` (every `"GOW3_*"` string in the code, ours or upstream's, the toggle bits of
`gpu/shim/gow3_toggles.h` and the `perf_*` / `present_*` ini keys), `headings.tsv` (every doc heading and
its anchor).

## Card format

`patches/<area>/<id>.md` (file name = id exactly, case included). Front matter is flat YAML in the form Obsidian
writes (`tools/kbfm.py` reads and writes it): `key: value`, lists one item per line (`key:` then `  - item`, empty
`[]`), values quoted where YAML would misread them, links to cards and issues as quoted wikilinks (`- "[[id]]"`).
Edit front matter through `kbfm` (or Obsidian), not by hand, so the form stays canonical:

| Key | Value |
|---|---|
| `id` | short and unique, the name the docs use where there is one (`M1`, `D2`, `T2`, `pool-kept-pages`) |
| `title` | one line |
| `digest` | one line, at most 160 characters: the single thing to know before touching this card's code (active: the invariant most likely to break; rejected / reverted: why and what not to retry; diagnostic: what it shows and its cost) |
| `area` | the folder: `memory`, `runtime`, `stage-a`, `stage-b`, `caches`, `present`, `ue4`, `deck`, `launcher`, `tooling` |
| `status` | `active`, `rejected` (measured, not kept; code may stay behind an off switch), `reverted` (code gone), `superseded` (+ `superseded_by: <id>`), `diagnostic`, `chore` (refactors, build fixes, comments) |
| `platforms` | `all`, `windows`, `linux` |
| `default_windows`, `default_deck` | `on`, `off`, `n/a`, `mixed` (explain under Interactions). Deck = the launcher's Deck Optimized preset with its switches |
| `origin` | `ours`, `bloodborne <commit>`, `upstream <version>`, `spacepepperoni <commit>`, `shadps4` |
| `class` | `G` general, `C` conditional (assumption under Invariants), `M` MediEvil-specific (fix-inventory.md's classes) |
| `commits` | short hashes, oldest first |
| `files` | repo-relative paths it changes (main files, not every touched line) |
| `symbols` | functions, types or variables it adds or changes (each must occur in one of `files`) |
| `switches` | `GOW3_*` variables, ini keys (`perf_*`, `present_*`), toggle bits as `toggle:Name` / `toggle2:Name` |
| `tests` | test IDs (`T-F6`, `N-30`, `Launch 15`) |
| `docs` | `file.md#anchor` under `docs/`; a split doc's section is `<stem>/<stem>-NN-<slug>.md#anchor` (anchors: `patchmap.py doc <file>`) |
| `issues` | issue records this card belongs to (`issues/<id>.md`), as wikilinks |
| `depends_on`, `conflicts_with`, `supersedes`, `related` | card IDs; the reason goes under Interactions |
| `checked` | date a separate agent or session last compared the card with the code and the docs (`2026-11-07`). Not "verified": that word is the user's (below) |

Body, in this order (all required except for `chore` cards):

- `## What it does`: two to five lines, mechanism first.
- `## Invariants`: what must stay true for it to be correct, and what breaks if it does not. Bullets, each one
  checkable in the code. The part to read before changing anything nearby.
- `## Interactions`: other patches it needs, conflicts with, masks or is masked by, with the reason.
- `## Evidence`: test IDs with the numbers, and what the user confirmed in game (quoted).
- `## History and pitfalls`: what went wrong, what was tried and dropped, which bug it caused or fixed. Dated
  entries; a statement a later result overturns stays, marked `(overturned <date>: <where>)`.

Keep a card under about 60 lines. Its detail lives in the docs it links.

## Words for how far a change has got

Use exactly these, in cards, LANDMINES.md, docs and commit messages (the user, 2026-11-07: with this many fixes,
loose wording makes a regression hard to trace):

- **found**: a problem seen in the code or a log; nothing changed yet.
- **confirmed in code / in a log**: the problem is real (the file and line, or the log and line, named).
- **fix built `<commit>`**: the change compiles; not run in the game.
- **run**: the build ran in the game; say where (PC / Deck, which launch) and what the log showed.
- **verified**: the user confirmed it in game, quoted, with the log line or number that goes with it.

Never write "fixed" alone. Switches: one per patch; a fix to an existing patch rides on that patch's switch unless
it could change performance or behaviour in normal play (then it gets its own, so it can be A/B'd).
