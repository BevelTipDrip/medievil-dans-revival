Part of [plan-linux-deck](../plan-linux-deck.md) · section 07

## 6. Remote dev loop for the Deck

### 6.1 Options

| Option | Deploy | Logs back | Start / stop | Verdict |
|---|---|---|---|---|
| **SSH (sshd on SteamOS, key login)** | `tar \| ssh tar -x` with Git Bash's tools today; rsync optional (below) | `scp`, or live `ssh tail -F` into a local file | `ssh` + `systemd-run --user` (Desktop Mode) or a Steam shortcut (Game Mode) | **Recommended**: everything Claude's Bash tool can drive, no daemon, nothing installed on the read-only root |
| Syncthing | continuous both ways | continuous | none | No: rescans and hashes during runs (skews the Deck's frames), no atomic deploy of a binary + libs, no way to start anything |
| SMB share | the Deck mounts a Windows share (`sudo mount -t cifs` each boot) | same share | none | No: needs root mounts and Windows sharing; running the game from the network is slow; no start/stop |
| Tiny HTTP log server (`python3 -m http.server` on the Deck) | — | `curl` | none | Logs only. Adds nothing SSH lacks |

**rsync:** SteamOS appears to ship it (guides use it with no install step, and Valve's devkit tooling uploads with
rsync [web]; check with `which rsync`). This PC has no rsync. Git Bash and MSYS2 (`C:\msys64\usr\bin`) have
`ssh`, `scp`, `tar` and `zstd` [code: checked]. To get rsync on this side, add MSYS2's package
(`pacman -S rsync` in the MSYS2 shell: the user's decision). Then call it from MSYS2's bash with MSYS2's own ssh
(`-e /usr/bin/ssh`), not Windows' `C:\Windows\System32\OpenSSH`. Tar over ssh is enough to start.

### 6.2 One-time setup on the Deck (the user)

1. Desktop Mode (Steam button > Power > Switch to Desktop) > Konsole.
2. `passwd`: set a password for `deck` (needed for `sudo`).
3. `sudo systemctl enable --now sshd`.
4. `ip -4 addr show wlan0`: note the address. A DHCP reservation in the router keeps it fixed.
   (`steamdeck.local` through mDNS may work from Windows too [inferred].)
5. On this PC, in a terminal where the password can be typed (Claude cannot type it):
   ```bash
   ssh-keygen -t ed25519 -f ~/.ssh/id_ed25519_deck -N ""          # Claude can run this one
   cat ~/.ssh/id_ed25519_deck.pub | ssh deck@<ip> 'mkdir -p ~/.ssh && chmod 700 ~/.ssh &&
     cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys'   # the user types the password once
   ```
6. `~/.ssh/config` on this PC. Git Bash and Windows OpenSSH both read `C:\Users\Ty\.ssh\config`:
   ```
   Host deck
       HostName <ip>
       User deck
       IdentityFile ~/.ssh/id_ed25519_deck
       IdentitiesOnly yes
       BatchMode yes
       ConnectTimeout 5
       ServerAliveInterval 15
   ```
7. Optional, after `ssh deck true` works without a password: `PasswordAuthentication no` in `/etc/ssh/sshd_config`
   on the Deck.
8. Power: in Desktop Mode, System Settings > Power Management: no sleep on AC. A sleeping Deck drops SSH.
9. After a SteamOS update, if `ssh deck` is refused, repeat step 3. Updates can reset `/etc`; `/home` (keys, distrobox,
   game, builds) stays [web].

### 6.3 Layout on the Deck

```
~/medievil-dev/src/          source tree (deployed from lab)
~/medievil-dev/data/         GOW3_DATA_DIR for dev runs: medievil.ini, out/, user/ (dev saves), mods
~/medievil-dev/logs/<tag>.log  one log per run
~/medievil-dev/next-run.env  the next experiment (tag + variables), written by Claude, read by deck-play.sh
~/medievil-dev/bin/deck-run.sh, deck-play.sh
~/Games/CUSA11227/           game files (01.00 or 01.02: open question)
~/Games/medievil-windows/    the Proton baseline package
```
Dev runs use their own data directory and saves. The user's save folder on this PC is never copied or touched
(START-HERE rule). Copying a save to the Deck is the user's call. `medievil.ini` on the Deck follows the PC's rules:
back it up before an edit, re-read it before a launch.

### 6.4 Commands Claude runs from here (Git Bash)

**Check the connection:** `ssh deck 'uname -r; cat /etc/os-release | head -3'`.

**Deploy the source:**
- (a) Default: tracked files from the working tree, uncommitted edits included, submodules with their applied
  patches:
  ```bash
  cd /c/Users/Ty/MediEvil/medievil_2019_pc_port
  git ls-files -z --recurse-submodules | tar --null -T - -czf - |
    ssh deck 'mkdir -p ~/medievil-dev/src && tar -xzf - -C ~/medievil-dev/src'
  ```
  - New untracked files are not included until they are added to git.
  - Deleted files stay on the Deck: now and then run `ssh deck 'rm -rf ~/medievil-dev/src'` and deploy again.
- (b) With git history on the Deck, if needed (step 3.2.6): `git bundle create <scratch>/lab.bundle lab`, then `scp`
  it, then `ssh deck 'cd ~/medievil-dev/src && git fetch ~/lab.bundle lab && git checkout -f FETCH_HEAD'`.
  This is not a push.
- (c) With rsync (after `pacman -S rsync` in MSYS2):
  `C:/msys64/usr/bin/bash -lc "cd /c/Users/Ty/MediEvil/medievil_2019_pc_port && git ls-files --recurse-submodules | rsync -az --files-from=- -e /usr/bin/ssh . deck:medievil-dev/src/"`.

**Game files, once** (several GB over Wi-Fi; USB-C Ethernet is faster):
`tar -cf - -C "/c/Users/Ty/MediEvil/Game Files" CUSA11227 | ssh deck 'mkdir -p ~/Games && tar -xf - -C ~/Games'`.

**Build** (never while a run is going on the Deck):
```bash
ssh deck "distrobox enter mdev -- bash -lc 'cd ~/medievil-dev/src && CC=clang CXX=clang++ GOW3_LTO=OFF bash build.sh > out/build.log 2>&1; echo exit \$?; tail -30 out/build.log'"
ssh deck "distrobox enter mdev -- bash -lc 'cd ~/medievil-dev/src && bash packaging/linux/appimage.sh > out/appimage.log 2>&1; echo exit \$?'"
```
Long builds: run them in the background (Bash `run_in_background`) and wait for the exit notice.

**Prepare the next experiment (no launch):**
```bash
ssh deck 'cat > ~/medievil-dev/next-run.env' <<'EOF'
TAG=deck-s5-baseline-800p
GOW3_FRAME_STATS=1
GOW3_GPU_PROFILE=1
EOF
```

**Launch, only after the user's explicit go for this launch:**
- Game Mode (normal case): the user presses Play on the "MediEvil dev" shortcut. That press is the go.
  `deck-play.sh` reads `next-run.env`, refuses to start while a build lock exists or the game already runs, and writes
  `logs/$TAG.log`.
- Desktop Mode (quick checks), Claude after the go:
  `ssh deck '~/medievil-dev/bin/deck-run.sh'`. It wraps `systemd-run --user --unit=medievil-dev --collect` with
  `DISPLAY=:0`, `WAYLAND_DISPLAY=wayland-0` and `XDG_RUNTIME_DIR=/run/user/1000`, so the game survives the ssh session
  ending.

**Watch and pull logs:**
- Live: `ssh deck 'tail -n +1 -F ~/medievil-dev/logs/<tag>.log' > research/docs/data/<tag>.log` (in the background;
  light).
- After the run: `scp deck:medievil-dev/logs/<tag>.log research/docs/data/<tag>.log`.
- Use the `deck-` tag prefix so Deck logs never mix with PC logs. The existing scripts (`flip_lows.py`, `series.py`,
  ...) read them unchanged.

**Stop (ask the user first, START-HERE rule):** `ssh deck 'systemctl --user stop medievil-dev'` (Desktop Mode), or
`ssh deck 'pkill -TERM -f medievil-runtime'`.

**Crash information:** `ssh deck 'coredumpctl list medievil-runtime | tail -3'`. For a backtrace,
`coredumpctl debug` inside the distrobox, where gdb lives.

**Profiling:**
- CPU: `perf` from the distrobox (it shares the host's PID namespace) on the running game. Check whether SteamOS's
  `kernel.perf_event_paranoid` needs lowering (needs sudo).
- GPU: `MESA_VK_TRACE=rgp MESA_VK_TRACE_TRIGGER=/tmp/rgp` in `next-run.env`. `touch /tmp/rgp` captures a frame. Pull
  the `.rgp` file and open it in Radeon GPU Profiler on this PC. The permissions RGP capture needs on SteamOS are
  [inferred], not checked.

The two scripts (`deck-run.sh`, `deck-play.sh`, ~40 lines each) belong in `research/tools/deck/` when step S1 starts.
This page only specifies them.
