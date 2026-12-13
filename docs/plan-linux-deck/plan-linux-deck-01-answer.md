Part of [plan-linux-deck](../plan-linux-deck.md) · section 01

## Answer

1. **The Linux build exists, and other people have run it on the Steam Deck. On `lab` it is untested.**
   - Upstream merged a Linux build and an AppImage script in 1.3.7 (#13). Testers ran that build on a Steam Deck and
     on desktop Linux.
   - `lab` has ~2,900 changed lines in `src/` and `gpu/shim/` since upstream 1.3.8, all built and run only on
     Windows. Every Windows call in them reads as guarded [code]. Whether `lab` compiles on Linux is unknown.
   - Two known Linux bugs are not fixed on `lab`:
     - the AvPlayer join hang after the first movie (upstream PR #68, open);
     - AppImage bundling that can clash with Mesa (#13 follow-up 2).
2. **Deck numbers so far are poor, and the evidence points at RADV rendering slowly before memory copies.**
   - Upstream builds on a Deck LCD: graveyard 7-13 FPS under Proton, 13-18 FPS with the native AppImage [report].
   - On one desktop RX 5700 XT, the same scene took 3.8x the GPU time per frame on RADV that it took on AMD's Windows
     driver. About eight passes took 10-25x longer [report].
   - Finding and fixing those RADV slow passes is likely worth more than any shared-memory change.
3. **Build environment: a Debian 13 distrobox on the Deck itself.** It needs no install on this PC. Podman and
   distrobox ship with SteamOS 3.5+ [web], and the container lives in `/home`, so SteamOS updates leave it alone.
   WSL2 on this PC is the faster alternative if the user wants it later.
4. **Quick baseline: yes.** The current `lab` Windows package (`dist/medievil-windows`) can run under Proton as a
   non-Steam game. It runs on the same RADV driver through Wine, so treat it as a lower bound (section 4).
5. **Shared-memory (UMA) fixes: real but second-order. Top three:**
   - U1: check which memory heaps the Deck exposes and size the port's fixed GPU buffers to them.
   - U2: CPU writes straight into host-visible arena memory instead of staging plus a GPU copy.
   - U5: in the long term, guest memory as GPU-visible memory (Bloodborne's AMD model).

   Three Linux CPU items probably matter more on a 4-core Deck than any of them (section 5.4):
   - the 960 Hz vblank tick spin;
   - pool views kept across a decommit, which is Windows-only today;
   - spin-yield waits.
6. **Dev loop: SSH with key login.**
   - Deploy: tar over ssh with Git Bash's own `tar` and `ssh` (rsync optional, through MSYS2).
   - Build: `ssh deck distrobox enter ...`.
   - Runs: in Game Mode the user presses Play on a Steam shortcut that runs the next prepared experiment. That press
     is the user's go for that launch.
   - Logs come back with `scp`, or are streamed with `ssh tail -F`.
