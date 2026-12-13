Part of [study-forks-survey](../study-forks-survey.md) · section 03

## 2. Porticus

Author `Porticus <flagguso@gmail.com>`. Every commit message ends with a Claude Co-Authored-By line, and the PR texts
are careful about what was and was not tested. Porticus tests on Linux: Bazzite and distrobox, RADV, an RX 9070 XT
and an RDNA3 desktop. On Windows they only check that it compiles.

### 2.1 `fsr-upscalers` (PR #61): FSR 3.1 / FSR 4.1.1 / FSR 3.1.6 frame generation on UE4's TAAU

Commits:
- [`82cb58e`](https://github.com/Porticus/medievil_2019_pc_port/commit/82cb58e125ab253e1101644fd9a1880d8c7243eb):
  30 files, +15,346 / -151. 12,538 of those lines are one fsr-vulkan patch with regenerated SPIR-V.
- [`9620962`](https://github.com/Porticus/medievil_2019_pc_port/commit/96209627a2aa5ae4452a21b7754195d2ea7cd2d6):
  Windows CRLF fix for the patches.
- [`d3a3e45`](https://github.com/Porticus/medievil_2019_pc_port/commit/d3a3e4520d05f34980a943563ae7e76d96979e3a):
  launcher texts; removes FSR 1 and the old Graphics page.

Based on 1.3.7 (`bb28370`).

**What it found about the UE4 frame** [code: `vk_neural_render.h/.cpp`, `ue4_motion.comp`]:

| Item | Value |
|---|---|
| TAAU compute shader (`r.TemporalAA.Upsampling=1`) | `0x9c89e98d32a43b49`; above ~71% screen percentage UE4 picks another permutation, `0xb373f39908ae979f` |
| View uniform buffer | 3,296 bytes, bound to the TAAU dispatch; "UE 4.21 FViewUniformShaderParameters" |
| Float offsets in it | `ViewToClip` 96 (row-major; `[1][1]` = 1/tan(fovY/2), `[3][2]` = near, reversed infinite Z); `ClipToPrevClip` 456; `TemporalAAJitter` 472 (current x, y then previous x, y, clip space, y up; pixels = v × size / 2); `ViewRectMin` 484; `ViewSizeAndInvSize` 488 |
| Inputs found among the TAAU's sampled images | velocity = the `R16G16Unorm` one; depth = the depth image or its `R32Sfloat` copy; scene colour = the first `R16G16B16A16Sfloat` |
| Velocity decode | encoded.x > 0: `(enc - 32767/65535) / (0.499 × 0.5)` = clip-space current − previous. 0 = static: reproject from depth with `ClipToPrevClip` (UE4's own TAA does the same) |
| Motion for FSR | `(-0.5 vx, 0.5 vy)` in view uv, × view size for pixels; depth `1 - z` for FSR 4 |
| HUD-less frame | the first full-screen draw (3 indices, 1 instance) into a display buffer after the TAAU is UE4's tonemapper. It is copied right after that draw is recorded (`vk_rasterizer.cpp` `DrawRecord`) |
| HUD over generated frames | `fg_hud_compose.comp`: where the game frame differs from its HUD-less copy by ≥ 2/255, it is UI and is copied over the generated frame |

**How it runs:**
- FSR runs right after the TAAU is recorded and **overwrites the TAAU's output** (`AfterDispatch`). The TAAU itself
  still runs, so its cost stays.
  - Our plan's design step 2 ("skip it and write the upscaler output into TAA's output") would save that cost.
  - Theirs is simpler and keeps every later pass unchanged.
- Frame generation is presented first, then the game frame, half a game-frame interval later.
  - It pauses when game frames come faster than 1.9× the refresh interval (hysteresis to 2.2×).
  - The refresh interval is measured from present waits, because GNOME paced a 120 Hz window at 60.
- Switches: `ue4_upscaler=taau|fsr3|fsr4` and `frame_gen` in medievil.ini, both live in the in-game menu;
  `GOW3_UE4_FSR3`, `GOW3_UE4_FSR4`, `GOW3_FRAMEGEN`, `GOW3_FG_STATS`, `GOW3_NR_DEBUG` (motion vectors drawn into the
  colour).
- fsr-vulkan patches 0003 and 0004:
  - 0003: retire bridge frames, reuse mapped constant buffers;
  - 0004: interpolation updated to SDK 2.4.0 sources with a separate colour rect, and regenerated SPIR-V.
- `vk_neural_render` also carries a "DLSSNR-AMD" hookup that is never compiled (`GOW3_HAVE_DLSSNR` undefined).

**Evidence**: 60 FPS with FSR 3.1 and FSR 4.1.1 at Quality on an RX 9070 XT; frame generation "works", pauses and
resumes against a 60 cap, and reaches 120 at a real 120 Hz [msg]. No image comparisons, no NVIDIA run, no Windows run.

**Ours**:
- `lab` and `deck-lab` have no TAAU hook, `vk_frame_gen`, `ue4_motion` or View-buffer offsets [code].
- Our motion-vector plan lists exactly these as unknowns ("Frame map: fill in at M0").
- Both branches have `fsr411/` and `vk_fsr4.cpp` from upstream, plus fsr-vulkan patches 0001 and 0002 only [code].

**Fit**:
- On the PC, M0-M3 and F0-F2 become "port and check" instead of "research". DLSS SR/FG ([plan-dlss.md](../plan-dlss.md))
  can take the same prepared inputs.
- On the Deck, FSR 3 in place of TAAU at our 80% scale costs GPU time on a power-capped APU [inferred]. Not a Deck
  priority.
- Our own pacing (Reflex, tick = cap, the vblank thread) differs from upstream 1.3.7's present path. The present-side
  half needs the most rework; the TAAU hook and `ue4_motion.comp` port nearly as-is [inferred].

### 2.2 Other Porticus branches

| Branch / PR | Commits | What | Evidence | Ours | Tag |
|---|---|---|---|---|---|
| `fix-particle-curve-injection` / #52 | [`40d105e`](https://github.com/Porticus/medievil_2019_pc_port/commit/40d105e8cf517c0d6c6e5e54aa0f632da85b6f11) | `MustCompileSync()`: the curve-injection vs/ps compile on the spot; everything else stays async | Linux RADV with the pipeline cache off; before/after screenshots of the crypt torch [msg]. Not tested on Windows | **New**: `lab` `vk_pipeline_cache.cpp:1216` has no exception [code] | both |
| `perf-frame-rate` / #57 | `78234ca`, `92b4d51`, `e06072e`, `f9d0bb8`, `25e312c`, `a61aab3`, `ef597f0` | (1) raise MediEvil's own `t.MaxFPS 60` to the engine rate at run time (finds the cvar from `GetMaxTickRate`'s code, like `r.SetRes`); (2) initial-exec TLS; (3) address-indexed region cache; (4) per-chunk first-free index; (5) `gettid` cache; (6) pool maps outside the table lock; (7) lock spin + own locks for the hook queue and pool | Linux RDNA3 1440p Ultra graveyard heavy 56-58 to 86-88, light 75-83 to 118; noise 3-6 FPS; each lock change A/B'd over ≥ 3 runs [msg]. Windows compile-checked only; the hook and pool spinlocks also run on Windows | (1) **have** differently: `3cf6d69` edits the Blueprint's `t.MaxFPS 30/60` strings to `00` (01.02). (2), (5), (6), (7): **have on `deck-lab`** via spacepepperoni's cherry-picks (D1, D2, D4, D5); credit Porticus. (3), (4): **have equivalents** (R1, R3) | Deck (2, 5-7), both (1) |
| `pad-hotplug-cursor` / #64 | [`ffa6a72`](https://github.com/Porticus/medievil_2019_pc_port/commit/ffa6a72d693515d84cabae0f74b0f471626778bb) | `SDL_HINT_JOYSTICK_THREAD`, set in `window.cpp` and in `runtime_pad.c`, whichever starts SDL first. In a container: `SDL_JOYSTICK_DISABLE_UDEV`, `SDL_HIDAPI_UDEV=0`. Logs "SDL gamepad added". Hides the pointer on pad input | Bazzite + distrobox, 8BitDo Ultimate: three reconnect cycles [msg]. Windows: CI only | Hotplug **new**. Pointer hiding **have** (Bloodborne's, `window.cpp:218-231`) | both |
| `trophies` (no PR) | [`f1b1f54`](https://github.com/Porticus/medievil_2019_pc_port/commit/f1b1f54209944f5e4b45d2b2ae88e4a8d14b1525) | `sceNpTrophy*` answered (`runtime_services.c` +235); `trophies.dat` (4 words of bits); overlay notice card + list (F8, R3+R2); launcher page with reset; icons from the player's `sce_sys/trophy/trophy00.trp`; texts in 9 languages "copied from trophy sites"; CJK system font; unit tests | Unit tests only (`tests/test_services.c`, `tests/test_trophies.py`) | **New**: we only have the import names (`src/import_names.inc:626-631`) | both |
| `xbox-glyphs` / #31 | `808e89b`, `f207c6b` | Reads back the 1024x1024 `InventoryButtonAtlas` when bound, matches it by XXH3, pastes a shipped 1024x64 Xbox strip over the top rows, rebuilds the mips | Options menu on 01.00 and 01.02 [msg] | Not wanted as is. The maintainer's review (2026-10-23) listed four problems: (1) the strip looks cut from the game's own atlas (game data in the repo); (2) a `scheduler.Finish()` from the bind-helper thread; (3) a blocking readback of every 1024² image twice a second; (4) a lost edit when the cache recreates the image. Our [study-glyphs.md](../study-glyphs.md) plan (CC0 art, pak-level) avoids all four. Its G6 runtime switch should keep (2)-(4) in mind | PC |
| `0102-compat`, `frame-analyzer-flatbuf-fix`, `native-output-4k-fixes` | — | Merged upstream (#26, #28, #29) | — | **have** | — |
| `pr-curve-images`, `pr31-images` | orphan branches | PR screenshots only | — | — | — |
