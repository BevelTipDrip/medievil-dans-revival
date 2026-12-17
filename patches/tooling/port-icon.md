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
  - 0900d08a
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

Upstream's `launcher/medievil.png` / `.ico` was a picture put together from publicly available renders of the game
(the user, 2026-12-16: an edited compilation, not a file taken from the game; GitHub issue #15 called it "the official
MediEvil PS4 app icon" and asked for an icon of the project's own before a catalogue would list it). Still game
artwork, so replaced. Since 0900d08a:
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

- The old icon is still in the git history and in the release downloads up to 2.5.2; not removed there (the user,
  2026-12-16: hard to manage for existing releases; open).
- Considered and not used: pixel-art skulls (one that reads as the game's character, one plain); the user chose
  the gravestone.
