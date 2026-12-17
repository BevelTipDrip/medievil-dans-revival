---
id: port-icon
title: "The port's own icon; the game's real icon only from the player's copy (issue #15)"
digest: "launcher/medievil.png / .ico are our own drawing (packaging/icon/make_icon.py), never game artwork; every icon shown at run time comes from the chosen game folder's sce_sys/icon0.png. Do not put game art back into the repo or the releases."
area: tooling
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - 7a5449bf
files:
  - packaging/icon/make_icon.py
  - launcher/medievil.png
  - launcher/medievil.ico
  - launcher/medievil_launcher.py
symbols:
  - shortcut_icon_file
  - shortcut_icon
  - set_icon
switches: []
tests: []
docs: []
depends_on: []
related:
  - "[[recomplauncher]]"
checked: 2026-12-16
---
## What it does

Upstream shipped the game's official PS4 app icon as `launcher/medievil.png` / `.ico` (GitHub issue #15: a
catalogue will not list a project that ships the game's copyrighted material). Since 7a5449bf:
- those two files are a drawing of our own, a gravestone under a crescent moon (the user's choice), written by
  `packaging/icon/make_icon.py` (Pillow; 256 px PNG, ICO with 16-256 px, the two smallest without stars and
  engraving). They are embedded in the program files (`packaging/windows/*.rc`, PyInstaller `--icon`), copied into
  the Windows package and used as the AppImage's icon;
- everything shown while the port runs is the player's own `sce_sys/icon0.png`: the launcher window (`set_icon`),
  the game window (run.py converts it) and, new, the shortcuts the launcher makes (`shortcut_icon_file`: an .ico
  or .png in the settings folder; the port's icon when no game folder is chosen). The launcher's banner is the
  player's `sce_sys/pic1.png` and always was.

## Invariants

- No game artwork in the repository or in a release: icons and banners come from the player's copy at run time.

## Evidence

- tests/test_launcher_controls.py (ShortcutTest). The image files tracked in the repo are these two and the README's
  screenshots (checked 2026-12-16).

## History and pitfalls

- The official icon is still in the git history and in the release downloads up to 2.5.2.
- Considered and not used: pixel-art skulls (one that reads as the game's character, one plain); the user chose
  the gravestone.
