---
id: pkg-unpacker
kind: issue
title: "Launcher PKG unpacker: base and update handling (EU 01.02 partial update; separate folders, issue #8)"
state: open
opened: 2026-11-15
updated: 2026-11-30
aliases:
  - "issue #8"
cards:
  - "[[upstream-0102-eu-support]]"
  - "[[game-update-0102]]"
---
## Now (2026-11-30)

The EU 01.02 update PKG is a partial update (alone it gave an empty sce_module; closed for that player, 2026-11-15).
Left in the launcher: (1) a `gp` PKG is unpacked alone without a check that a base game is there; (2) the resume
shortcut skips files already present at the same size, so an update unpacked over a base keeps any same-size changed
1.00 file; (3) a folder without `sce_module/libc.prx` starts and fails with a raw "No such file". Fix proposed, not
built. Issue #8 (2026-11-30): separate base and update folders / .pkg without merging: doable; the unpacker / update
handling needs an overhaul anyway.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "PKG unpack: EU 01.02 update alone" row;
  "From GitHub issues" #8.
- `scripts/pkg_extract.py --list` (the US 01.02 update is cumulative: 50 files, 26 GB, all 11 modules).

## Timeline

- 2026-11-15: a player's EU 01.02 update alone gave "prepare failed: ... sce_module\libc.prx"; he unpacked the base
  too (closed for him); the launcher fix proposed: detect gp, merge by overwriting (same-size skip only when resuming
  the same PKG), a plain "game folder incomplete" message.
- 2026-11-30: issue #8 triaged (the user): launcher work.
