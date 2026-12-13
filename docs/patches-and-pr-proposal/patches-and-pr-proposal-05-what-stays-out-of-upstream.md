Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 05

## 3. What stays out of upstream

- **`research/`** (docs, logs, traces, Ghidra / RenderDoc / WPR scripts): never pushed (repo-boundaries.md; the fork
  is public).
- **Local test scripts**: `research/tools/run-game.ps1`, `launcher.cmd`, `tee_run.py`, `wpr-*.ps1`, the S2 memory
  defaults that live in `run-game.ps1`.
- **Lab-only diagnostics** listed above, unless a PR needs one counter to prove itself; then a minimal one in the
  existing `GOW3_FRAME_STATS` style.
- **Reverted pairs** (`684cd8f` / `a07f709`, `e384aa1` / `6b86c75`, `0705e49` / `bc60b8b`): history only.
- **V3**: superseded by upstream 1.3.4 / 1.3.5.
- **B1, D1, P2** until a test shows a gain without the side effects.

**Bloodborne-derived code.** `bc0e1d6` (L5) is Bloodborne 0.3's `liverpool.cpp` change; `a2a81fe` (B1) ports
Bloodborne 0.4's targeted waits; D2 borrows only the idea of `NotePreciseUpload`. The Bloodborne port's files carry
`SPDX-License-Identifier: GPL-2.0-or-later` and its README says "GNU GPL v2 or later" (repo-boundaries.md says
"GPL-2.0"; the files say "or later"), the same licence as this port, which itself forked from Bloodborne v0.2. So
its code may go upstream: keep the shadPS4 / Bloodborne copyright headers, name the Bloodborne commit and files in
the commit message and the PR record's Attribution section (pr-checklist.md). Nothing from MGS2-Lab or the MGS4 tool
is in any of these changes (they were read for the busy-wait idea only, which was not built).
