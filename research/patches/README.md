# Moved: research/patches is in the knowledge base

Since 2026-12-13 the patch cards live on their own branch, `kb`, checked out once at `C:\Users\Ty\MediEvil\kb\`
(`git worktree add C:/Users/Ty/MediEvil/kb kb` if it is missing), so every code branch and worktree reads the same
copy and nothing drifts per branch.

- `research/patches/<area>/<id>.md` is now `C:\Users\Ty\MediEvil\kb\patches\<area>\<id>.md`; code comments that
  cite `research/patches/...` mean that path.
- `py -3.14 research/tools/patchmap.py <command>` still works from a code checkout: it runs
  `kb/tools/patchmap.py` against that checkout.
- How the documentation works: `C:\Users\Ty\MediEvil\kb\docs\HOW-DOCS-WORK.md`.

Do not add files here: edit the cards in the knowledge base and commit there.
