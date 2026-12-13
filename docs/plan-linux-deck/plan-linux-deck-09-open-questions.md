Part of [plan-linux-deck](../plan-linux-deck.md) · section 09

## 8. Open questions

1. Which game build goes on the Deck: 01.00 (the reference: patches and addresses checked against it) or the merged
   01.02 (`E:\MediEvil\CUSA11227-0102`, best performance so far)? Maybe both, for comparisons.
2. Deck model: LCD (60 Hz, 40-60 range) or OLED (90 Hz, 45-90)? It decides the caps worth offering.
3. SteamOS version and channel; BIOS UMA setting (1 GB default or 4 GB). (S0 answers both.)
4. Is the user fine with a Debian distrobox in `/home` on the Deck (~3-5 GB with toolchain and build tree [inferred])?
   Or would they rather install WSL2 on this PC for faster builds later?
5. Should Claude add rsync to MSYS2 (`pacman -S rsync`), or stay with tar over ssh?
6. Game Mode runs through a "MediEvil dev" Steam shortcut that runs whatever `next-run.env` says: is that the way the
   user wants to give the go? Or should every launch be started by Claude in Desktop Mode after a written go?
7. Should a copy of the user's save go to the Deck (dev data directory only), or should runs start from new saves?
8. Is it fine to port upstream PR #68 (open, not merged; GPL-2.0, by dvilelaf) into `lab` with credit?
9. Does MediEvil render correctly at 16:10 (1280x800), or does it need 1280x720 letterboxed? Test in S5/S6.
