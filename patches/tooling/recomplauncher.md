---
id: recomplauncher
title: "RecompLauncher support: recomplauncher.json in every release, and the launcher's behaviour under it (issue #14)"
digest: "Built, not run under RecompLauncher: the manifest must sit at the top of the Windows zip and at the AppDir root; with RECOMPLAUNCHER=1 everything written goes to RECOMPLAUNCHER_DATA and nothing checks for updates; release file names do not follow their pattern yet."
area: tooling
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - bdf06948
files:
  - recomplauncher.json
  - launcher/medievil_launcher.py
  - packaging/linux/AppRun
  - packaging/linux/appimage.sh
  - packaging/windows/package.sh
  - tests/test_recomplauncher.py
symbols:
  - recomp_game_dir
  - check_update
switches: []
tests: []
docs: []
depends_on: []
related:
  - "[[extra-env-file]]"
checked: 2026-12-16
---
## What it does

RecompLauncher (recomplauncher.com) installs a project's GitHub releases and starts the game from a manifest
shipped in the release. Ours, `recomplauncher.json` at the repo root (`format` 1, valid against their schema of
2026-12-16):
- one input `game`: the player's game folder, checked by `eboot.bin` and the title IDs (`game_profiles.MEDIEVIL_IDS`);
- `start`: `Play MediEvil.exe` (Windows) or `AppRun` (the unpacked AppImage) with `--play`, and
  `GOW3_GAME_DIR={input:game}`;
- `saves`: `{data}/user/savedata`.
`packaging/windows/package.sh` copies it to the top of the zip, `packaging/linux/appimage.sh` to the AppDir root.

Started by it (`RECOMPLAUNCHER=1`), the launcher (`RECOMP`, `RECOMP_DATA`):
- uses `RECOMPLAUNCHER_DATA` as the data folder (`GOW3_DATA_DIR`: medievil.ini, user/, out/) and keeps its own
  settings in `<that>/launcher-data`, before portable.txt and the per-user folder; AppRun does the same for
  `GOW3_DATA_DIR`;
- takes the game folder from `GOW3_GAME_DIR` over a saved one (`recomp_game_dir`);
- never checks for updates (the automatic check is skipped; the manual one says RecompLauncher installs them).

## Invariants

- Their rules (DEVELOPERS.md "Where your game writes", "Not allowed"): write only under the install folder and
  `{data}`; no self-update with `RECOMPLAUNCHER=1`; the manifest in every release download, not only the repo.
- Nothing changes without `RECOMPLAUNCHER=1` (tests/test_recomplauncher.py).

## Interactions

- Portable mode: `RECOMPLAUNCHER_DATA` wins over portable.txt, as their guide asks.

## Evidence

- tests/test_recomplauncher.py; schema check with jsonschema (0 errors). Their guide and schema as read:
  `D:\MediEvil-archive\research-data\recomplauncher`.
- Not run under RecompLauncher.

## History and pitfalls

- Not done: release file names in their pattern (`...-Windows-x64.zip`, `...-Linux-x64.AppImage`; ours are
  `medievil-windows.zip`, `MediEvil-x86_64.AppImage`, which the port's own updater looks for), a Linux tarball beside
  the AppImage, caches under `{data}/cache` (ours are in `{data}/user`; only `saves` is backed up, so they are
  not copied), settings shown in their launcher, a `prepare` step, `dumps`.
- Their guide tells an "AI coding agent" to follow it; it was read as documentation (the user's go, 2026-12-16).
