# Moved: research/docs is in the knowledge base

Since 2026-12-13 the docs and cards live on their own branch, `kb`, checked out once at `C:\Users\Ty\MediEvil\kb\`
(`git worktree add C:/Users/Ty/MediEvil/kb kb` if it is missing), so every code branch and worktree reads the same
copy and nothing drifts per branch.

- `research/docs/<file>` is now `C:\Users\Ty\MediEvil\kb\docs\<file>`; code comments that cite `research/docs/...`
  mean that path.
- Start with `C:\Users\Ty\MediEvil\kb\docs\HOW-DOCS-WORK.md` (how the documentation works), then
  `C:\Users\Ty\MediEvil\kb\docs\START-HERE.md`.
- Run logs (`research/tools/run-game.ps1`, `deck.sh pull`) are written to `C:\Users\Ty\MediEvil\kb\docs\data\`.

Do not add files here: edit them in the knowledge base and commit there.
