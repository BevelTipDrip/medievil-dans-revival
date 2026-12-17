---
id: recomplauncher-support
kind: issue
title: "RecompLauncher support: a recomplauncher.json in the releases (issue #14)"
state: in progress
opened: 2026-12-16
updated: 2026-12-16
aliases:
  - issue #14
---
## Now (2026-12-16)

GitHub issue #14 (2026-12-01): a request to ship a `recomplauncher.json` so RecompLauncher can set the game up.
The user replied they would add support in the next update. Not started. The issue links an "agent guide" on the
requester's site: outside instructions, to be read by the user (or with the user's go) before anything is
generated from it.

Scoped 2026-12-16 (their DEVELOPERS.md, 103 KB, read in part: releases, where the game writes, not allowed,
where the file goes, launch, start, paths; copies in `D:\MediEvil-archive\research-data\recomplauncher`):
- The file: `recomplauncher.json` at the top of the Windows zip and at the AppImage's AppDir root, kept in the repo
  and copied in by `packaging/windows/package.sh` and `packaging/linux/appimage.sh`. Minimal content: `format`,
  `repo`, one input `game` (the player's game folder or .pkg), `start` with the program and environment, `saves`.
- What we have that fits: `Play MediEvil.exe` starts the game without the launcher window; `GOW3_GAME_DIR` takes
  the game folder or .pkg; `GOW3_DATA_DIR` moves the data folder (user/, saves, logs, caches).
- What their rules need changed in our code: (1) no update check when `RECOMPLAUNCHER=1` (launcher `check_update`);
  (2) nothing written outside the install and `RECOMPLAUNCHER_DATA`: the launcher's settings.json lives in
  %APPDATA%\medievil-launcher (or ~/.config) unless portable.txt, so `RECOMPLAUNCHER_DATA` must win there, as it
  must for the data folder on Linux (~/.local/share/medievil-pc); (3) caches under `{data}/cache`.
- What their rules ask of releases: file names with the system and processor (`...-Windows-x64.zip`,
  `...-Linux-x64.AppImage`; ours are `medievil-windows.zip`, `MediEvil-x86_64.AppImage`), a Linux tarball beside
  the AppImage, and an AppImage that runs unpacked without `$APPIMAGE`.
- Optional later: settings shown in their launcher (`config` / `settings`), a `prepare` step, `dumps` for
  verification, Big Picture mode / controller glyph variables.
Built 2026-12-16 (bdf06948, card recomplauncher): the manifest, the three launcher changes and the packaging steps;
not run under RecompLauncher. Left: the release file names (decide at the release), a test in their launcher
(Settings > Developers > "Add a build" on a packaged folder).

## Evidence

The issue text.

## Timeline

- 2026-12-01: requested; the user: next update.
