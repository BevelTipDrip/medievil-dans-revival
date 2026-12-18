# Plan: a diagnostics toolkit in the launcher (player bug reports with data)

Status: **first tool built 2026-12-17** (af4b080a: the Diagnose page with the one-launch RenderDoc capture, phase 3 in a
small form, pulled forward for issue #11's reporter; the user agreed). Drafted as pre-release 2.5.4 on 2026-12-17 with the upscaler stretch fix (the user publishes).
The rest is the plan of 2026-12-03.
Answered 2026-12-17 (the user): 7 release-build captures; 8 captures, dumps and traces never on GitHub; until the
upload exists the player sends large files over Discord or a private link; 12 a page of its own ("Diagnose"). It is for the user to review. Open questions are in section 12.

Tags: [repo] = read in this repo. [measured] = measured on this PC on 2026-12-03 from files already on disk. No game
launch, no capture, no admin. [web: URL] = an outside source. [estimated] = a guess that still needs a test.

## 1. Goal

A player who hits a bug picks one preset in the launcher and follows a few short steps. The launcher arms the right
recorders for the next launch. The player plays and presses one key at the problem. After the game closes, the
launcher builds one package. It shows what is inside and asks before anything is sent. Then it uploads the package
to storage only the developer can read, or saves it for GitHub / Discord.

Cost matters: the developer works for free. Hosting should cost nothing at the expected volume. It must stay under
about $1 a month even if someone abuses it.

### Non-goals

- No new logging in the release runtime. The release-build rule holds: tooling is compiled out
  (`GOW3_DEV_TOOLS`, card `tooling/dev-tools-build`) [repo]. Every tool here is external (WPR, PresentMon,
  RenderDoc) or is already allowed in release (flip trace, crash dumps, F12 / Shift+F12) [repo].
- No analysis on the player's PC. Packages go to the developer. The developer runs the existing `research/tools`
  scripts.
- No silent background collection, no telemetry. Every capture is armed by the player, for one launch.
- No public upload of private data. Crash dumps, ETW traces and RenderDoc captures never go to GitHub (section 9).

## 2. What exists today [repo]

| Piece | Where | State |
|---|---|---|
| Bug report page | `launcher/bug_report.py`, `build_report()` in `medievil_launcher.py` (~line 2650) | Kinds (crash, graphics, performance, input, other, feature). Redacts the home folder, user, PC and player names, Steam IDs and e-mails. Builds `medievil-report-<time>.zip` with logs, ini, settings and the newest crash dump if it fits. Opens a filled-in GitHub issue. Comment in the file: "No account, token or upload of our own" |
| Dev build switch | Advanced > Diagnostics, `dev_executable()`, `dev_diagnostics_off_reason()` (~line 3342) | Starts `out/medievil-runtime-dev.exe` if it exists. **The Windows zip and the AppImage do not ship it**; `dev_build_missing()` says so |
| Flip trace | `present_frame_trace=1`, `GOW3_FLIP_TRACE`; `user/logs/flip-traces/flip-trace-<date-time>.csv` | In release. Written at exit (a killed game writes nothing). `start` / `wall` rows align it with ETW and PresentMon QPC times |
| WPR | `research/tools/wpr-jitter.wprp` (`Jitter`, `JitterGpu`), `wpr-session.ps1`, `wpr-hotkey.ps1`, `wpr-common.ps1` | Ring buffer, F8 saves. One UAC prompt per session (self-elevating script). Never the built-in `CPU` profile for pacing: it cost 10.5% of the game's CPU and caused the bumps it "showed" (frame-jitter-capture skill) |
| WPR + PresentMon | `research/tools/capture-session.ps1` | One UAC prompt at start. F6 = PresentMon 60 s (`--v1_metrics --qpc_time`), F8 = save the WPR ring. Beeps. The pairing found the overlay cause in P20 (study-p20-60fps-pacing.md section 15) |
| RenderDoc | `run.py` (`GOW3_RENDERDOC=<prefix>`, `GOW3_RENDERDOC_CMD`) wraps the game in `renderdoccmd capture -w -c` | Works with any build. F12 / Print Screen saves `<prefix>_frameN.rdc`. **The in-app API hook (`video_core/renderdoc.cpp`) is not compiled**: `gpu/CMakeLists.txt:224` drops it and `gpu/shim/gow3gpu.cpp:464` stubs every function. Deck: `VK_LOADER_LAYERS_ENABLE=VK_LAYER_RENDERDOC_Capture` plus remote trigger `research/tools/renderdoc/trigger_capture.py` (card `tooling/renderdoc-capture`) |
| Crash dumps | `src/probe.c` `write_crash_dump` | Small dump by default (types `0x1065` and below, "a few seconds"). `GOW3_CRASH_DUMP=full` adds a full one. `user/crashdumps/` |
| Hang capture | hang-crash-capture skill | `cdb -pv ... .dump /mhtu`. Players do not have cdb |
| Screenshots / raw frames | F12 PNG, Shift+F12 raw dump (8 frames, one folder per session) | In release [repo, card `tooling/upstream-screenshots`] |

Keys the game and runtime already use: F7 (Dan trace, dev build), F9 and F10 (UE4 upscaler, motion-vector view),
F11 (frame analyzer, dev build), F12 (screenshot; also RenderDoc's capture key), Shift+F12 (raw dump), Insert (menu,
or the player's own key) [repo]. F6 and F8 are free and already used by the capture scripts.

## 3. Which build each tool needs

Rule: **performance presets always use the release build.** The dev build changes timing: frames over 6 ms were
10.1 a minute (release) against 68.6 (dev) in the 2026-11-16 A/B (memory note release-build-no-tooling,
study-tooling-off-cost.md) [repo].

| Tool | Build | Why |
|---|---|---|
| Logs, settings, flip trace | release | Allowed in release |
| PresentMon | release | External, ETW |
| WPR (all profiles) | release | External, ETW. Symbols: the developer needs the exact exe of that version (DWARF; `etw_common.runtime_base` finds the load address) |
| RenderDoc | release by default | External layer. Release has no Vulkan object names (`SetObjectName` returns early); replays find draws by position anyway (renderdoc-replay skill). Dev build optional for named objects |
| Crash dump, hang dump | release | Crash dump is in release; the hang dump is written by the launcher (section 4.6) |
| F11 frame analyzer, frame stats, GPU profile, Dan trace (F7), PhysX query stats, copy-fault log | dev | Compiled out of release. Only when the developer asks for it |

**Getting the dev build to players.** It is not in the packages today. Option A: publish
`medievil-runtime-dev-<version>.zip` as an extra release asset. The launcher downloads it on demand into `bin/dev/`
and checks a SHA-256 the launcher carries. The dev exe is 144 MB [measured: `out/medievil-runtime-dev.exe`];
zipped about 45-55 MB [estimated from the release zip: 80 MB for the whole package]. Option B: no dev build for
players in v1. All the presets in section 6 work without it. Recommended: B first, A later if the developer asks for
dev-only data often.

## 4. The tools

### 4.1 Flip trace (all presets that judge frames)

- Start: one launch only. The launcher passes it in the environment for that run, not by editing `medievil.ini`.
  `run.py` lets a variable already set win (`given = set(env)`, run.py:140) [repo]. But an explicit
  `GOW3_FLIP_TRACE=<path>` would be reused by an in-game "Apply and restart" and overwrite the file. Small change
  needed: a `GOW3_FLIP_TRACE_ON=1` switch in `run.py` that picks a new `flip_trace_path()` each start, like the ini
  key does.
- Stop: the game writes it at exit. The player must close the game normally.
- Size [measured]: 17 MB for 733,419 rows (about 8 rows a frame, about 91,000 frames). Deflate 4.6x, xz 9.7x.
  About 2-3 MB a minute raw at 120-240 FPS [estimated from that file].
- Packaging: the whole file, Deflate. Trimming to the last N minutes is possible but not worth it.
- The `-views.bin` beside some traces (146 MB) comes from `GOW3_STALE_DETECT`, a dev diagnostic. Never packaged.

### 4.2 PresentMon (Performance, Stutter)

- What it adds over the flip trace: the display side. `msBetweenDisplayChange` (what reached the screen),
  `PresentMode` (Independent Flip or composed), `msUntilDisplayed`, dropped frames. Runs with PresentMode other
  than Independent Flip are not valid for pacing (research-dxgi-layer-2026-11-29.md section 5) [repo].
- Binary: PresentMon 2.5.1 console, 0.96 MB [measured], MIT licence. Recommended: ship it in the Windows zip under
  `tools/presentmon/` with its licence. Alternative: download from the GitHub release on first use and check a pinned
  SHA-256.
- Admin: needs administrator rights or membership in "Performance Log Users"
  [web: https://github.com/GameTechDev/PresentMon README, "User access denied"]. It runs inside the elevated helper
  (4.4), so no second prompt.
- Start / stop: the helper starts it when the game process appears (`--process_name medievil-runtime.exe
  --v1_metrics --qpc_time --no_console_stats --session_name MediEvilDiag-PM --stop_existing_session
  --terminate_on_proc_exit`). It records the whole session: it is small. The F8 mark (4.4) notes the QPC time. The
  packager keeps a window around each mark, for example 90 s before to 30 s after.
- Size [measured]: 60 s = 0.99 MB at 60 FPS, 1.94 MB at 119 FPS (7,139 rows), 3.6 MB at 237 FPS; about 270 bytes a
  row. Deflate 7.2x, so 60 s at 119 FPS is about 270 KB.
- Columns: keep all 20 v1 columns. The existing tools (`pm_align.py`, the P20 scripts) read v1. Dropping columns
  saves almost nothing after Deflate.
- Overhead: small, but not measured on this PC [estimated]. P20 found that overlays, not PresentMon, disturbed the
  frames (study-p20-60fps-pacing.md section 15).

### 4.3 WPR (Performance, Stutter; Hang only by request)

`wpr.exe` is part of Windows 10 / 11 (`C:\Windows\System32\wpr.exe`, version 10.0.26100 here, with `-compress` on
`-stop`) [measured]. Players install nothing. Our `.wprp` file ships with the launcher.

Profiles (the user's light / heavy / CPU / GPU):

| Name | Profile | Contents | Use |
|---|---|---|---|
| CPU (light) | `wpr-jitter.wprp!Jitter` [repo] | Context switches and ready events without stacks, 1 kHz sampled stacks, DPC / ISR | Stutter, CPU-bound slow areas |
| GPU (light) | `wpr-jitter.wprp!JitterGpu` [repo] | Jitter + DxgKrnl (GPU queue packets, presents, video memory), disk I/O, hard faults | **Default for players**: one capture covers CPU and GPU, so no sequence is needed |
| Present (proposed) | `JitterPresent`, not made (study-p20-60fps-pacing.md 8.3) [repo] | JitterGpu + DXGI, Win32k, DWM and PresentMon's own DxgKrnl keywords | Later: `PresentMon --etl_file` rebuilds the CSV from the ETL, so no live PresentMon is needed |
| Heavy | built-in `CPU` + `GPU` (`wpr -start CPU -start GPU`) | Stacks on every context switch | Hangs, loading stalls. **Never for frame pacing** (10.5% CPU cost, the frame-jitter-capture skill) [repo] |

The user asked about a sequence (CPU first, then GPU) if both together are too heavy. The light profiles already
combine them: JitterGpu adds GPU events without stacks. Only the heavy pair might need a sequence. It is only for
hangs, where timing does not matter, so: no sequence in v1.

**Player ring size.** Our profiles hold 3,072 one-MB buffers (3 GB) [repo]. That is too much for a player with
16 GB of RAM: kernel logger buffers are non-paged memory [estimated]. Proposed: `JitterPlayer` and `JitterGpuPlayer`
variants with 512 or 1,024 buffers, picked by installed RAM (512 MB under 24 GB, else 1 GB).

Sizes [measured]: 3 GB of ring is about 75-90 s at 237 FPS (frame-jitter-capture skill), so about 35-40 MB a
second. Saved rings on disk are 250 MB to 3.4 GB (`research-data/wpr`, about 60 captures). A 1 GB ring would hold about
25-30 s at 237 FPS and more at 60-120 FPS [estimated].

Compression [measured on a 192 MB slice of `session-20261128-014000.etl`]: Deflate 3.9x, zstd-3 3.9x, zstd-19 5.0x
(32 MB slice), xz 5.9x (32 MB slice). WPR's own `-compress` ratio is **unknown** (phase 0 test). Expected package:
a 1 GB ring is about 250 MB with Deflate [estimated].

Start / stop:
- The elevated helper (4.4) runs `wpr -cancel -instancename MediEvilDiag` (clears a leftover session), then
  `wpr -start <wprp>!JitterGpuPlayer -instancename MediEvilDiag`.
- **F8 = "mark the problem"**: `wpr -marker "F8 <n>"`, the time written to `marks.json`, then
  `wpr -stop <etl> "MediEvil <preset>" -skipPdbGen -compress -instancename MediEvilDiag` and a restart of the ring.
  Up to 3 saves a session. Beeps as in `capture-session.ps1`: one = saving, two = saved, low = failed.
- Restarting the ring stalls the game briefly (23 ms present, P20) [repo]. During a PresentMon window the restart
  waits, as `capture-session.ps1` does now.
- Save into a real path. WPR refuses a results path that goes through a junction (`wpr-common.ps1`) [repo].
  OneDrive-redirected folders may do the same [estimated]. Resolve with `os.path.realpath` and check free space.
  The existing script refuses to restart below 10 GB free.
- The helper always ends with `wpr -cancel`. A session left running keeps its memory until cancelled or a reboot
  [estimated]. Each new helper start cancels any leftover first.

Privacy: an ETL holds every running process's name and command line, image paths with the user name, thread names
and hardware details. It cannot be edited like text. `wpr -merge ... -supresspii` "suppresses personally
identifiable information" [web: https://learn.microsoft.com/en-us/windows-hardware/test/wpt/wpr-command-line-options].
What it removes is not documented. Phase 0 checks whether a merge with `-supresspii` keeps the data the `etw_*`
tools need. Until then: private upload only, with explicit consent (section 9).

### 4.4 Admin rights: one elevated helper per capture session

WPR's kernel logger needs administrator rights. The Microsoft docs say only administrators and LocalSystem can start
and control the NT Kernel Logger; "Performance Log Users" is not enough
[web: https://learn.microsoft.com/en-ie/windows/win32/etw/configuring-and-starting-the-nt-kernel-logger-session,
https://geoffchappell.com/notes/windows/etw/security.htm].

| Option | Friction | Safety | Verdict |
|---|---|---|---|
| **A. One elevated helper per session** (`MediEvil.exe --capture-helper <session.json>` started with ShellExecute "runas") | One UAC prompt when the player presses Start, before the game | The prompt is the consent. The helper is frozen code with a fixed set of actions | **Recommended.** It is how `capture-session.ps1` works now [repo] |
| B. WPR / PresentMon elevating themselves | WPR cannot. PresentMon `--restart_as_admin` opens its own console and takes focus (`presentmon-capture.ps1`) [repo] | Fine | Two prompts, focus theft. No |
| C. Scheduled task "run with highest privileges", made once | None after setup | **Bad.** The port lives in a user-writable folder (portable zip). Any program running as the user could change what the task runs and get admin without a prompt | No |
| D. A Windows service | None after install | Same problem, plus an installer | No |
| E. Add the user to "Performance Log Users" once | One admin step, then sign out and in | PresentMon works without prompts; WPR still does not. A standing right for any process of that user | Optional, PresentMon-only users |
| F. Run the launcher elevated | One prompt | The game would run elevated too; files owned by admin; drag and drop blocked | No |

Helper design (A):
- A new role in `run_role()` (`medievil_launcher.py:126`), next to `--run` and `--script`. It is **not** `--script`:
  the elevated process must never run a file path it was given.
- Input: a session file in the launcher's captures folder. It holds the preset, the profile names (only from a
  fixed list), the output folder (must be under `<user>/diagnostics/`) and the keys. The helper checks each value.
- It shows a small window: "Recording for MediEvil: F8 marks the problem. Stop". Global hotkeys work across
  integrity levels (WM_HOTKEY is posted by the system). The non-elevated launcher cannot send messages to it (UIPI),
  so they talk through files: `status.json` written by the helper, a `stop` file written by the launcher.
- It ends on Stop, when the game process exits plus 10 s, or after 2 hours. Every path ends with `wpr -cancel` and
  stops PresentMon.
- The UAC prompt says "Unknown publisher": the exe is not signed. Signing is optional (section 12).

### 4.5 RenderDoc (Graphical glitch)

- Player step: install RenderDoc from renderdoc.org. Nothing else.
- Find it: the registry key the shadPS4 code uses (`HKLM\SOFTWARE\Classes\RenderDoc.RDCCapture.1\DefaultIcon`,
  `renderdoc.cpp:41`) [repo], then `renderdoccmd.exe` beside it. Fallback: `C:\Program Files\RenderDoc`.
- Checkbox in the toolkit: "Run the next game under RenderDoc". One launch only; the launcher clears it after the
  run. It sets `GOW3_RENDERDOC=<diagnostics>/<session>/rdc/capture` and `GOW3_RENDERDOC_CMD`. `run.py` already wraps
  the game (`run.py:376`) [repo]. No admin.
- Trigger: F12 or Print Screen (RenderDoc's own keys). F12 also saves the port's PNG screenshot, which helps
  (card renderdoc-capture: "one press probably does both", not tested) [repo]. Optional later: a "Capture now"
  button that runs `qrenderdoc --python trigger_capture.py` against the local target [repo script].
- No admin. The game runs slower under RenderDoc. No frame-time data from such a run (card renderdoc-capture) [repo].
- Linux desktop: the same with `renderdoccmd` from the RenderDoc tarball. Steam Deck: only the loader variable;
  injection "kills the runtime" (card renderdoc-capture) [repo].

**Do .rdc files start large, or grow on processing?** They start large. RenderDoc writes the file once at capture
time, compressed with LZ4, a fast codec. zstd is used "off-line (not at capture time)"
[web: https://renderdoc.org/docs/credits_acknowledgements.html]. Opening or replaying a capture does not change the
file. [measured]: the 42 MediEvil captures on D: (39 under `port-research-data`, 3 under `research-data/renderdoc`)
are **1.1-2.8 GB** each. A 1080p capture is 1.56 GB and a Steam
Deck (800p) capture is 1.22 GB, so the size barely depends on resolution. The likely reason is the guest-memory
buffers the emulator binds [estimated]; a phase 0 replay can confirm it (`resource_usage.py` or a size list).

Making it smaller [measured on `menu_frame14681.rdc`, 1,137 MB]:
- `renderdoccmd convert -f in.rdc -o out.rdc -c rdc` re-saves with zstd: **807 MB (71%) in 22 s.** RenderDoc is
  already installed, so the launcher can run it.
- Zip on top of that: 1.0x. Store it uncompressed in the package.
- Deflate on the raw file: 1.3-1.4x, worse and slower than the convert.

Sending: about 0.8-2 GB after the convert. Too big for GitHub (25 MB) or Discord (20 MB). Needs the private upload
(section 10) or a cloud link the player makes. A capture also holds the game's assets (copyrighted) and may hold
paths. **Never public.**

Lighter first step for glitches, no install: F12 screenshots plus Shift+F12 (8 raw frames) [repo]. The size of the
raw frames depends on `DumpRaw`'s format and is not measured [estimated: tens to hundreds of MB at 4K].

### 4.6 Crash and hang dumps

- Crash: the runtime writes the small dump itself [repo]. Measured sizes of the current small dump: 65-159 MB.
  `medievil-20261125-193622-12700.dmp` (151 MB): Deflate 4.6x (33 MB), zstd-3 5.8x (26 MB) [measured]. Most
  packages with a dump are a bit **over** GitHub's 25 MB (`ATTACH_LIMIT` in `bug_report.py`) [repo]. That is why
  the current page often cannot attach it. Full dumps (15 GB measured) are never packaged.
- Hang: new button "The game is frozen: save its state". The launcher writes a minidump of the running
  `medievil-runtime.exe` with `MiniDumpWriteDump` from `dbghelp.dll` (part of Windows) through ctypes. Flags as cdb's
  `/mhtu`: handles, threads, unloaded modules; stacks are always included. The process belongs to the same user, so
  no admin [estimated: standard Windows rights for one's own processes]. Size not measured [estimated: tens of MB].
  The developer then symbolizes it as in the hang-crash-capture skill.
- Linux: the runtime's `Fault:` block in the log. Core dumps are out of scope for v1.

### 4.7 Logs and settings

As today (`report_files()`): `last_run.log`, `last_run.1.log`, three older runs, `medievil.ini`, `settings.json`,
`extra-env.txt`, `mods.json`, `patches.json`, all through `redact()` [repo]. A run log is 45-56 KB and compresses
4.9x with Deflate [measured]. New: a `manifest.json` (section 7).

### 4.8 Linux and Steam Deck

| Need | Windows | Linux desktop | Steam Deck |
|---|---|---|---|
| Frame times | flip trace + PresentMon | flip trace + MangoHud log | flip trace; MangoHud log only in Desktop Mode (gamescope needs mangoapp; plain MangoHud is "not supported" there) [web: https://github.com/flightlessmango/MangoHud README] |
| CPU / GPU trace | WPR | `perf` (needs root or `perf_event_paranoid`); later | Not in v1 (SteamOS has no perf, read-only system) |
| GPU capture | RenderDoc | RenderDoc tarball + `renderdoccmd` | Loader variable + remote trigger only [repo] |
| Crash | small dump | log `Fault:` block | log `Fault:` block |
| Sending | upload or GitHub | upload or GitHub | **Upload matters most**: no drag and drop in Game Mode (`game_mode()`) [repo] |

MangoHud logging: `output_folder` (required), `log_duration`, `autostart_log`, `toggle_logging` (default
`Shift_L+F2`) [web: MangoHud README]. Linux v1 = logs, flip trace, crash lines and the upload. Everything else is
"Windows only" in the UI.

## 5. The toolkit in the launcher

- A new page "Diagnostics" reached from the bug report page ("Add recorded data") and from Advanced. It replaces
  the folded "Diagnostics (for development)" block; the dev switches move to an "Expert" fold on the same page.
- At the top: the presets (section 6), each a big button with one line under it.
- Under them: "Single tools" for the developer and testers: Record PresentMon, WPR ring (light CPU / light GPU /
  heavy), Run under RenderDoc, Flip trace, Save a freeze dump.
- Every armed state shows a bar on the Play page: "Recording armed: Performance. F8 marks the problem. [Cancel]".
- After the run: the package screen (section 7).
- Texts in English and Russian next to each other, other languages through `lang.py` [repo]. Short sentences.

## 6. Report presets (draft player texts)

Each preset arms tools for **one launch**, then builds **one package**.

| Preset | Tools | Admin | Package size |
|---|---|---|---|
| Crash | logs, small crash dump | no | <1 MB without dump; about 26-33 MB with it |
| Frozen game | logs, freeze dump from the launcher | no | tens of MB [estimated] |
| Performance (slow in one place) | flip trace, PresentMon, WPR JitterGpuPlayer, 1 F8 mark | yes (1 prompt) | about 5 MB without WPR; about 150-300 MB with it [estimated] |
| Stutter (hitches while playing) | same, up to 3 F8 marks | yes (1 prompt) | same, times the number of marks |
| Graphical glitch | F12 screenshots, Shift+F12 raw frames, RenderDoc capture (if installed), logs | no | 10-200 MB without RenderDoc; about 0.8-2 GB with it |

Performance and Stutter also have a "without the recorder" choice. It needs no admin and no upload: flip trace and
logs only, a few MB, small enough for GitHub.

### Draft texts

**Crash**
> Nothing to set up. After a crash, open this page and press **Make report**. The launcher adds the crash file the
> game saved.

**Frozen game**
> Leave the frozen game open. Press **Save the frozen game's state** here and wait for "Saved". Then close the game
> and press **Make report**.

**Performance**
> 1. Press **Start**. Windows asks once for permission: the recorder needs it.
> 2. Press **Play**. Go to the place where the game runs badly.
> 3. Stay there for one minute. Do not pause or switch windows.
> 4. Press **F8**. Two beeps mean it is saved.
> 5. Close the game. The launcher builds the report.

**Stutter**
> 1. Press **Start** and allow the recorder once.
> 2. Play as usual. Right after a stutter, press **F8**. It saves the last half minute. Up to 3 times.
> 3. Close the game. The launcher builds the report.
> Tip: after switching windows (Alt+Tab), wait a minute before pressing F8. Switching causes stutters of its own.

**Graphical glitch**
> 1. Optional, for the best report: install RenderDoc from renderdoc.org, then tick **Capture with RenderDoc**.
>    The game runs slower with it. That is normal.
> 2. Press **Play** and go to where the glitch shows.
> 3. While it is on screen, press **F12**. If it flickers, also press **Shift+F12** (it saves 8 frames in a row).
> 4. Close the game. The launcher builds the report. A RenderDoc capture is large (about 1-2 GB).

Notes for the instructions:
- Overlays (RTSS, the NVIDIA overlay, Discord) can change frame pacing (P20) [repo]. The package records which of
  a fixed list of known overlay processes ran. Only names from that list are checked; there is no full process list.
- The key checks use `key_taken()` [repo]: F8 must not be one of the player's own bindings. Otherwise pick F6 or
  ask for another key.

## 7. Packages

One zip per report: `medievil-report-<yyyymmdd-hhmmss>-<preset>.zip` in `<user>/bug-reports/`.

```
manifest.json      preset, launcher / runtime version, exe SHA-256 and size, platform, GPU lines,
                   marks (QPC + wall time), files (name, size, sha256, compressed?), consent choices
report.txt         the player's text + system summary (redacted, as today)
logs/              last_run.log, last_run.1.log, runs/*.log, medievil.ini, settings.json, ... (redacted)
frames/            flip-trace-*.csv; presentmon-*.csv (+ .times.txt)
wpr/               <preset>-<n>.etl (wpr -compress), times.txt
renderdoc/         *_frameN.rdc (after renderdoccmd convert)
screens/           F12 PNGs, Shift+F12 dump folder
dumps/             small crash dump or freeze dump
```

- Compression: zip from Python's standard library, both platforms. Deflate level 6 for text: logs 4.9x, flip trace
  4.6x, PresentMon 7.2x [measured]. Explorer can open it.
- Already-compressed data (WPR `-compress`d ETL, converted .rdc, PNG): stored without compression.
- If WPR's `-compress` turns out weak (phase 0), Deflate the ETL instead (3.9x [measured]) at level 1 to keep the
  launcher fast.
- Not zstd or 7z in v1. zstd is in Python 3.14's standard library, but the AppImage carries Python 3.13 [repo:
  `packaging/linux/appimage.sh:75`], and Explorer cannot open zstd zips. xz gives about 2x more on text, but text is
  already small. On the big files it gains little (ETL 5.9x against 3.9x) and is about 50 times slower.
- The exe SHA-256 matters: ETL and dump symbols need the exact build. Keep every release's `medievil-runtime.exe`
  (the dist zips, the H: backup).
- The package screen lists each file with its size and a checkbox. Totals. Which files are private. Buttons:
  **Upload** (section 10), **Save zip** (opens the folder), **Open GitHub issue** (the current flow, with the
  upload's report ID filled in).

## 8. Size summary

| Output | Raw | In the package | Source |
|---|---|---|---|
| Run log | 45-56 KB | ~10 KB | [measured] |
| Flip trace, ~10 min | ~17 MB | ~3.7 MB | [measured] |
| PresentMon 60 s | 1.0-3.6 MB (60-237 FPS) | 0.14-0.5 MB | [measured] |
| WPR JitterGpu ring save | 250 MB-3.4 GB (3 GB ring); 0.5-1 GB (player ring) | ~25% with Deflate; WPR `-compress` unknown | [measured] / [estimated] |
| RenderDoc capture | 1.1-2.8 GB | 71% after `renderdoccmd convert` | [measured] |
| Small crash dump | 65-159 MB | ~17-22% | [measured] |
| Freeze dump | ? | ? | [estimated: tens of MB] |
| Full crash dump | 15 GB | never | [measured] |

## 9. Privacy and consent

What each file can hold:

| File | Personal data | Redaction | Where it may go |
|---|---|---|---|
| Logs, ini, settings | paths, user / PC / player names | `redact()` [repo] | GitHub, Discord, upload |
| Flip trace | timings, wall clock | none needed | anywhere |
| PresentMon CSV | process name, PID, timings | none needed | anywhere |
| ETL (WPR) | all process names and command lines, image paths (user name), hardware | not possible as text; `-supresspii` to test | **private upload only** |
| Crash / freeze dump | process memory: may hold environment variables (user name, PC name, home folder) and paths | not possible | **private upload only** |
| RenderDoc capture | the game's assets and frame; possibly paths | not possible | **private upload only** |
| Screenshots | the game's picture; the player name if shown | none | GitHub, upload |

Rules:
- **GitHub issue attachments are reachable by anyone with the link.** Only logs, traces, CSVs and screenshots go
  there. The launcher never offers private files for GitHub.
- Consent is per package, on the package screen: the list of files, what each may hold (one line), where it goes,
  how long it is kept (14 days, then deleted automatically), who can read it (only the developer). Private files are
  unticked until the player ticks them.
- The upload returns a delete token, kept in the launcher. "Delete my upload" works until the 14 days are over.
- The developer stores nothing longer than needed. A trace kept for a study is copied into `research-data` by the
  developer, with the player's consent asked on the issue.
- The Worker stores no IP address. Per-IP limits use a hash with a daily salt.
- A line in the README / privacy note: what is collected, where, for how long, how to delete it.

## 10. Upload: options and the recommendation

The app is public GPL code. **Any key in it is public.** So the app must hold no storage credential. The safe pattern
is a small server that hands out uploads and enforces limits.

| Option | Price | Size limits | Secret in the app? | Retention / privacy | Verdict |
|---|---|---|---|---|---|
| **Cloudflare R2 + Worker** | Free tier 10 GB-month, 1 M Class A, 10 M Class B ops a month; then $0.015/GB-month, $4.50 per M Class A; **egress free** [web: https://developers.cloudflare.com/r2/pricing/]. Workers Free: 100,000 requests a day, 10 ms CPU a request [web: https://developers.cloudflare.com/workers/platform/limits/] | Request body 100 MB on the Free plan [same page], so upload in parts. Multipart for large files | No: the Worker uses an R2 binding. No S3 keys anywhere | Private bucket. Lifecycle rules delete after N days and abort unfinished multipart uploads (default 7 days) [web: https://developers.cloudflare.com/r2/buckets/object-lifecycles/] | **Recommended** |
| R2 presigned URLs only | same | PUT only; HTML-form POST not supported; up to 7 days. Content-Length limits not documented [web: https://developers.cloudflare.com/r2/api/s3/presigned-urls/] | The Worker signs them (S3 key as a Worker secret) | same | Weaker size control than streaming through the Worker. Second choice |
| Backblaze B2 + Worker | 10 GB free; $6.95/TB-month; egress free up to 3x the stored amount; Class A-C calls free [web: https://www.backblaze.com/cloud-storage/pricing] | 5 GB per single upload; larger in parts [estimated] | B2 key as a Worker secret | Lifecycle rules exist [estimated] | Fine, cheaper storage, but more moving parts. Backup option |
| GitHub issue attachments | free | 25 MB files, 10 MB images [web: https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/attaching-files; repo `ATTACH_LIMIT`] | no; the player drags the file in a browser; no API for this | **Public link**, kept forever | Keep for small, non-private packages (today's flow) |
| GitHub release assets | free | 2 GB a file [estimated] | Needs a token with write access to the repo | public | No |
| Discord | free | 20 MB on free accounts since August 2026 (was 10 MB) [web: https://support.discord.com/hc/hi-in/articles/25444343291031-File-Attachments-FAQ]. Webhook limits not confirmed | A webhook URL in the app can be used by anyone to spam the channel | Server members see it | Keep the "Discord instead" link for chat only |
| catbox / litterbox | free | not stated on the FAQ page [web: https://catbox.moe/faq.php] | no | Public links. Catbox keeps files until 2 years without access | No: public, third party |
| gofile | free | guest uploads; guest files said to expire after ~10 days; sources conflict [web: third-party wrappers, e.g. https://rclone.org/gofile/] | no | Public link, third party | No |
| Dropbox file request | free | 2 GB a file on Basic; uses the developer's storage (2 GB total on Basic). No account needed for uploaders [web: https://help.dropbox.com/share/received-file-request] | The browser flow needs none; the API flow needs the developer's token in the app | private | Only as a manual fallback link |
| Google Drive | free 15 GB | | A service-account key in the app would give away the Drive | private | No |

### 10.1 Recommended design: R2 + one Worker + one Durable Object

```
launcher ──POST /v1/reports {preset, sizes, version}──> Worker ──> Durable Object "budget": reserve bytes or refuse
         <── {id, part_size 64 MiB, delete_token} ──
launcher ──PUT /v1/reports/<id>/parts/<n> (≤ 64 MiB)──> Worker ──> R2 uploadPart (streamed, length checked)
launcher ──POST /v1/reports/<id>/complete──> Worker ──> R2 complete; notify the developer (Discord webhook = Worker secret)
launcher ──DELETE /v1/reports/<id> (delete_token)──> Worker ──> R2 delete; budget released
```

- Endpoint on the free `*.workers.dev` subdomain. No domain to buy.
- Object keys `reports/<yyyy-mm-dd>/<id>/<file>`. The id is random (128 bits), shown to the player as a short code
  for the GitHub issue or Discord.
- Limits, all in the Worker, before any byte is written:
  - per package: at most 2.5 GB (a large RenderDoc capture plus the rest);
  - per IP hash: 3 packages and 5 GB a day;
  - globally: 10 GB a day and **40 GB stored at most** (the Durable Object keeps the count, exact across locations).
    Durable Objects are on the Workers Free plan (SQLite backend; 100,000 requests a day, 5 GB stored)
    [web: https://developers.cloudflare.com/durable-objects/platform/pricing/]. The Rate Limiting binding is only
    "eventually consistent" per location, so it is not used for the budget
    [web: https://developers.cloudflare.com/workers/runtime-apis/bindings/rate-limit/];
  - a switch the developer can flip: "codes only". Then an upload needs a one-time code the developer gives out on
    an issue. For when someone abuses the endpoint.
- Lifecycle: delete after 14 days; abort unfinished multipart uploads after 1 day.
- The launcher: Python standard library only (`urllib.request`), a thread, a progress bar, resume after an error
  (it keeps id, upload id and done parts in a small JSON), retries per part.
- Developer access: `wrangler r2 object get`, or `rclone` with an R2 token that exists only on the developer's PC.
  A later `research/tools/report_open.py` unpacks a package, checks the exe hash and runs the first analyses
  (`flip_lows.py`, a PresentMon summary, `etw_export.py` span).

### 10.2 Cost

- Expected: about 20 large packages a month at about 400 MB, kept 14 days, is about 4 GB-month on average. Inside
  the 10 GB free tier. Operations: a few thousand Class A a month, against 1 million free. Workers and the Durable
  Object stay on the Free plan. **$0 a month.**
- Worst case with the caps: 40 GB stored all month is (40 - 10) x $0.015 = **$0.45 a month**. Operations stay far
  below the free amounts (10 GB a day / 64 MiB is about 160 parts a day). The Workers Free plan cannot bill: over
  its limits, requests fail. So abuse costs at most about $0.45 a month and a full upload box.
- Not verified: whether turning on R2 asks for a payment method even on the free tier. The billing FAQ calls R2 a
  subscription add-on and shows free usage as $0 lines
  [web: https://developers.cloudflare.com/billing/understand/faq/]. Expect to add a card.
- Without the caps the risk is open-ended (R2 storage bills per GB). **The caps are not optional.**

## 11. Phases and effort

Effort is the developer's time with Claude, rough.

| Phase | What | Effort | Needs |
|---|---|---|---|
| 0. Measure | `wpr -compress` ratio and time on a JitterGpu ring; ring length for 512 MB / 1 GB at 60, 120 and 237 FPS; PresentMon whole-session overhead (A/B, release build); what `-supresspii` removes and whether the `etw_*` tools still work; one release-build .rdc size and why it is large; freeze-dump size from Python. | 0.5-1 day | user's go per launch; admin for WPR |
| 1. Packages without admin | `bug_report.py` grows: manifest, presets, package screen with sizes and checkboxes, private / public rules. Crash and Frozen game presets (freeze dump with ctypes). Flip trace for one launch (`GOW3_FLIP_TRACE_ON` in `run.py`). Tests in `tests/`. | 2-3 days | none |
| 2. Recorder | `--capture-helper` role, the session file, the helper window, F8 marks, beeps, cleanup. `JitterPlayer` / `JitterGpuPlayer` in `wpr-jitter.wprp`. PresentMon in the zip (licence in the package). Performance and Stutter presets. | 2-3 days | phase 0 numbers |
| 3. RenderDoc | Find the install, one-launch checkbox, capture folder per session, convert step, Graphical glitch preset. Optional "Capture now" button. | 1-2 days | RenderDoc installed (it is, here) |
| 4. Upload | Worker + Durable Object + R2 bucket with lifecycle rules (about 200 lines of JS, wrangler deploy), the launcher uploader with resume, report ID in the issue, delete button, developer notification. | 2-3 days | Cloudflare account; Node.js for wrangler on the developer's PC (to install only with the user's go) |
| 5. Linux / Deck | Upload in Game Mode, MangoHud log in Desktop Mode, RenderDoc on Linux desktop. Optional: the dev build as a release asset. | 1-2 days | Deck tests |
| 6. Developer side | `report_open.py`, a `research/docs` page on reading player packages, a skill update (frame-jitter-capture, hang-crash-capture). | 1 day | |

Order: 0 → 1 → 4 → 2 → 3 → 5 → 6. Upload comes before the recorder: crash dumps already miss GitHub's limit today,
so the upload helps at once.

Each phase gets a patch card (`research/patches/tooling/...`) and `patchmap.py` facts, as usual.

## 12. Risks

- **Abuse of the upload endpoint.** Mitigated by the caps, the daily budget, lifecycle deletion and the "codes only"
  switch. Remaining risk: the box is full for a day.
- **A WPR session left running** after a helper crash holds up to 1 GB of memory until cancelled or rebooted. The
  helper always cancels; the next start cancels any leftover. A Windows restart also clears it [estimated].
- **Unknown publisher UAC prompt** may scare players. Text before the prompt says why it appears. Code signing
  would fix it; free signing for open-source projects exists (SignPath Foundation) [estimated, not researched].
- **Recorders change what they measure.** WPR light profiles still add a few spikes (frame-jitter-capture skill);
  the ring restart stalls the game briefly [repo]. The F8-then-close flow keeps restarts rare.
- **Junction / OneDrive paths** break WPR saves [repo]. Real paths and a free-space check before arming.
- **Big uploads on slow connections** (1-2 GB RenderDoc). Resume after a break; show the time left; allow "save zip
  only".
- **Symbols.** ETL and dumps are useless without the exact exe. The manifest records the SHA-256; every release's
  exe must be kept.
- **Changed principle.** `bug_report.py` says "no upload of our own" [repo]. The upload changes that and adds a
  privacy duty (retention, deletion). The user decides (question 1).
- **Steam Deck:** no WPR / PresentMon; RenderDoc only with the loader variable. Set expectations in the UI.

## 13. Open questions for the user

Answered 2026-12-03 (the user):
- 1: yes, an upload service of our own (Cloudflare R2 + Worker, account with a card) is fine: needed for things to run
  smoothly.
- 3: ship PresentMon in the zip if its licence allows (MIT: yes, with its licence text in the zip's licences folder).
  Also add quick links or a downloader for RenderDoc (link to the official installer; RenderDoc is MIT too, but it is
  installed software and large: link or download on demand, do not bundle).
- 5: the admin presets are visible to every player, with a note (what the UAC prompt is for, that it is one session).
- 10: yes, a Discord notification for new uploads. Also mirror the GitHub bug reports to Discord (at least as
  notifications): a GitHub repository webhook to a Discord webhook URL with `/github` appended (Discord's
  GitHub-compatible endpoint), issues events only; no code needed.

Still open:

2. Retention 14 days? Caps: 2.5 GB a package, 10 GB a day, 40 GB stored?
4. The dev build for players: not in v1 (recommended), or as a release asset downloaded on demand?
6. F8 as the one "mark the problem" key (F6 only in the single tools)?
7. RenderDoc captures from the release build (no object names), or the dev build when available?
8. Agree that ETLs, dumps and RenderDoc captures never go to GitHub, even when small?
9. Linux / Deck scope for v1: logs, flip trace and upload only?
11. Code signing for the launcher (UAC prompt shows a publisher)?
12. Should the new page replace Advanced > Diagnostics, or sit beside it?


