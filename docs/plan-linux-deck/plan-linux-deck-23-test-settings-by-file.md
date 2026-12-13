Part of [plan-linux-deck](../plan-linux-deck.md) · section 23

## Test settings by file (2026-11-03, the user's request; `a15b5cb`)

Steam launch options stay plain. Claude writes each run's settings over SSH to
`~/.local/share/medievil-pc/extra-env.txt` (one `KEY=VALUE` a line, `#` comments; keys starting `GOW3_`, `RADV_`,
`MESA_`, `AMD_`, `VK_`, `SDL_`); `run.py` applies them on every start (Steam, launcher, `--play`), overriding the
environment, and logs `Extra environment (...): ...`. The same file works on Windows in the port's data folder.
Deployed AppImage `e91d5b79` (`a15b5cb`); backups `.56e323b`, `.8072f54` beside it.
