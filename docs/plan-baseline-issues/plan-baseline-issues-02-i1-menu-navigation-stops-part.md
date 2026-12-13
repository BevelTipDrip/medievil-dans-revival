Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 02

## I1. Menu navigation stops part-way

**The user:** "pressing start lets you move through the first few menu items, then you can't actually get back to the
menu, further inputs do nothing. The 'options' menu is similar, you can't go down past the item that lets you see the
controls."

What is known (read):
- The run used `4K_native`: the runtime changes the resolution live through `r.SetRes` (`src/runtime_extra.c:563-583`;
  log: `Native output: r.SetRes 3840x2160 (live resolution change)`).
- The README's known limits already say: "After a live resolution change the debug menu's gamepad navigation cannot
  reach its right-hand column: switch to 1080p ... to use the cheats, then back." Same symptom class (UMG widget
  navigation / focus geometry stale after the viewport size changes), now seen in the normal menus.

Hypothesis H1a: the live `r.SetRes` change breaks UMG navigation. **Test T-I1a:** same settings with
`render_resolution=native` (no live change) only. Menus work → H1a holds; next: find what UE4 needs after a
resolution change (e.g. viewport / DPI / widget geometry refresh) or start the game at the target size.
Menus still broken → input path (`src/runtime_pad.c`), controller vs keyboard, next.

**The user (2026-10-18): DualSense controller; 4K monitor at 3840x2160.** So `4K_native` is the right mode for this
display (supersampling to a 1080p output would be a downgrade), and I1 has to be fixed, not worked around.
`output_res=1920x1080` in the ini does not matter here: it only feeds the port's temporal upscaler
(`vk_temporal_upscaler.cpp:283-299`), which is off for MediEvil.

### I1 research (2026-10-18, verified in `out/eboot.elf` of 01.00)

- UE 4.21 (`++UE4+Release-4.21`). The game's display metrics (0xb68fd0, `FDisplayMetrics`-like: width/height +0/+4,
  rects +0x18/+0x28, 9 callers) and work area (0xb6d640, by vtable) are computed **once and cached** (flag 0x5b1d2c8,
  rect 0x5b1d2cc). Default rect {0,0,1920,1080} (rodata 0x3cbe750, checked).
- Only if the int at **0x5b1d1d8 = `r.PS4Allow4kOutput`** ("Allows the engine to allocate 4k backbuffers if a 4k tv
  is detected", read-only, 0 by default) is non-zero do they open VideoOut (`mov edi,0xff; xor esi,esi` → open),
  read the resolution status and use **3840x2160** when the display is taller than 1080 (`movabs rax,0x87000000f00`
  at 0xb69072 / 0xb6d6c9, checked). Checks: `cmp dword [rip→0x5b1d1d8],0; vmovups (default rect); je` at
  0xb69027/0xb69032 and 0xb6d689/0xb6d696 (checked with capstone).
- The game's own `OVERBITE/Config/PS4/PS4DeviceProfiles.ini` `[PS4_Neo_4k DeviceProfile]` sets
  `+CVars=r.PS4Allow4kOutput=1` (checked); profile chosen PS4 → PS4_Neo → PS4_Neo_4k (display height ≥ 1081). **A PS4
  Pro on a 4K TV boots with 4K display metrics: the shipped, tested path.**
- The port: VideoOut reports `GOW3_INTERNAL_WIDTH/HEIGHT` (default 1920x1080, `gpu/shim/core/emulator_settings.h:25-26`),
  `sceKernelIsNeoMode` = 0. The live `r.SetRes` itself is processed properly by the engine (render threads recreated
  in run 1's log), but the cached display metrics / work area stay 1920x1080.
- Mechanism (UE4 4.21 general knowledge, not verified in this binary): the SWindow / Slate hit-test grid keep the
  1080p size while UMG lays out at DPI 2.0 for 2160p, so widgets beyond the 1080p area are outside the grid and gamepad
  navigation (`FHittestGrid::FindNextFocusableWidget`) cannot reach them: matches all three symptoms.
- VideoOut has one port: a second `sceVideoOutOpen` while open → `RESOURCE_BUSY` (`driver.cpp:124-127`), and
  `sceVideoOutClose` closed the main port whatever handle it was given. Unknown: whether the game's display query runs
  before its main open (image 0x685e91).

### I1 fix, attempt 1 (lab change L3, built 2026-10-18 03:00, not yet run)

Opt-in: `GOW3_UE4_BOOT_4K=1` with `render_resolution=4K_native`; without it nothing changes.
- `patches/MediEvil.xml`: new patch "4K display metrics at boot" (`isEnabled=false`): `9090` at 0xf69032 and 0xf6d696
  (the two `je`, image + 0x400000). Compiled by `scripts/patches.py` to exactly two 2-byte writes at image 0xb69032 /
  0xb6d696 (checked).
- `run.py`: in that case report a 3840x2160 VideoOut (`GOW3_INTERNAL_WIDTH/HEIGHT`), add the patch to `GOW3_PATCHES`,
  and do not set `GOW3_UE4_SETRES` (no live change). The 512 MB pool patch stays (enabled by default).
- `video_out.cpp`: warning when a second open is refused (`gow3: main port already open: second open refused`), and
  `sceVideoOutClose` ignores an invalid handle instead of closing the main port.
- Python tests: same 12 pre-existing failures (GoW3 patch fixtures, Linux packaging, launcher versions) as clean
  `upstream/main` in a scratch worktree (109 run, 29 skipped): nothing new.

Test T-I1b (the user): launcher Render resolution = 4K native, then
`run-game.ps1 -Env @{GOW3_UE4_BOOT_4K='1'} -Tag i1-boot4k`. Expect in the log: `Patches: ... '4K display metrics at
boot'`, **no** `Native output: r.SetRes`, **no** `second open refused`; the picture at 4K from the main menu; menus
and the debug menu fully navigable with the DualSense. If `second open refused` appears, the query came after the
main open: next attempt is an alias handle for a second open.

### T-I1b result (2026-10-18 ~03:20-03:25): not verified yet

- The user: "that fixed the menu-bug for 4k output, it can be navigated now."
- But the only log is from **03:20**: a **launcher** run at `4K_native` (`Patches: ... 11 writes from ['Native 4K
  framebuffer pool (512 MB)']`, `Native output: r.SetRes 3840x2160 (live resolution change)`): the **old** path, not
  the 4K boot. Saved as [data/launcher-4k-native-live-setres-2026-10-18-0320.log](../data/launcher-4k-native-live-setres-2026-10-18-0320.log).
- The scripted run started at 03:23 (`medievil.ini.bak-i1-boot4k`) left no log: **`run-game.ps1` bug**: run.py only
  prints, the launcher is what writes `last_run.log`, so the script copied the stale 03:20 log. Fixed: the script now
  runs run.py through `research/tools/tee_run.py`, which writes the output to `data\<tag>.log` (UTF-8) as the
  launcher does (tested with a dummy command: output, UTF-8 and exit code pass through).
- **The user (2026-10-18): the menus were checked in the scripted run (`GOW3_UE4_BOOT_4K=1`); the 03:20 launcher run
  was closed right after opening (Alt+F4).** → **I1 fix verified in game by the user** (4K output, menus fully
  navigable with the DualSense). H1a stands.
- Caveat: that run has no log (script bug above), so the log-side expectations (patch line, no live r.SetRes, no
  refused second open) are unconfirmed. Get them from the next scripted 4K run before this becomes a PR.

If H1a holds, fix directions (to research): (a) after `r.SetRes`, do what UE4 does after a normal resolution change so
UMG navigation uses the new geometry; (b) start the game at 3840x2160 so no live change is needed (the comment at
`src/runtime_extra.c:555-560` says the base PS4 renderer sizes its buffers from the display size at start: look at
what the runtime's VideoOut reports and whether a 4K start size is possible).
