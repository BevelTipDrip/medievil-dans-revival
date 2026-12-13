Part of [plan-linux-deck](../plan-linux-deck.md) · section 05

## 4. Quick baseline: the Windows build under Proton

**Yes, do it first.** The current `lab` package is `dist/medievil-windows/` (built 2026-11-03 14:35;
`MediEvil.exe` = frozen launcher, `Play MediEvil.exe` = `--play`). Upstream testers already run upstream builds this
way on the Deck [report]. `lab` carries the CPU fixes measured on this PC (fix-inventory: lean barriers, HZB remap,
S2, ring reuse, R2/R3, M1...). So this baseline also answers whether `lab` already beats upstream on a Deck.

Steps (the user, once; Claude copies the files):
1. Claude: `tar -cf - -C dist medievil-windows | ssh deck 'mkdir -p ~/Games && tar -xf - -C ~/Games'`, and the game
   folder the same way (section 6.4).
2. The user, Desktop Mode: Steam > Add a Non-Steam Game > `~/Games/medievil-windows/MediEvil.exe`; Properties >
   Compatibility > force Proton Experimental (or the GE build the testers used).
3. Game Mode: start it. In the launcher choose the game folder (`Z:\home\deck\Games\CUSA11227`), output 1280x720 or
   1280x800, VSync on, limit 30. Then Play: the user's go.
4. The launcher writes `<saves folder>/last_run.log` (`launcher/medievil_launcher.py:1921-1925`). With the default
   saves folder that is inside `~/Games/medievil-windows/` [inferred], reachable over ssh.

What differs from a native build:

| Area | Under Proton | Native |
|---|---|---|
| GPU driver | The same RADV, through winevulkan (thin 64-bit thunks) | RADV directly |
| Guest memory | Windows placeholders + section views, emulated by Wine (on mmap). M1 keep-views active | memfd + mmap, no keep-views |
| Write faults | SIGSEGV > Wine's exception dispatch > the port's vectored handler (slower per fault [inferred]) | SIGSEGV handler directly (`src/probe.c:313-320`) |
| Locks / waits | SRW locks, `WaitOnAddress`, waitable timers through Wine (NTSync on recent SteamOS [web]) | pthreads / futex, `sleep_until` |
| Thread placement | CPU sets / priorities mostly ignored by Wine [inferred] | nice values |
| Limiter | Reflex absent, Precise used (same as native AMD) | same |
| Paths, saves | `Z:\` paths, launcher in Wine Tk | native paths, `~/.local/share/medievil-pc` |

It is a lower bound for native performance, and a fair comparison of `lab` against upstream on the Deck, but not a
measure of Linux-specific fixes.
