Part of [plan-linux-deck](../plan-linux-deck.md) · section 02

## 1. Current state of Linux

### 1.1 What exists [code]

| Piece | State | Where |
|---|---|---|
| Build script | `build.sh` has a Windows branch (MSYS2, CMake builds the exe) and a Linux path: CMake builds `out/gpu/libgow3gpu.so` (shared library), then the C runtime is compiled and linked by a direct `$CC` call with `-no-pie -rdynamic` | `build.sh:8-35` (Windows), `:36-52` deps check, `:73-80` GPU library, `:91` runtime link, `:94` gpu-check, `:95-112` `--test` unit tests |
| Compiler | Linux default is `cc` (often GCC). **GCC 14 fails on `src/actor_hook.h:26`** (`_Static_assert` in a header included from C++); Clang builds it [report, PR #70]. README says `CC=clang CXX=clang++` | `build.sh:36-43`, `packaging/linux/README-Linux.md` "Building it yourself" |
| Vulkan headers | Need **1.4.363+** (`VK_DRIVER_ID_MESA_KOSMICKRISP`, `VK_VALVE_shader_mixed_float_dot_product`); 1.4.328 fails [report, PR #70] | `vk_instance.h/.cpp` |
| GPU library linkage | Shared on Linux, static on Windows; runtime symbols resolve against the executable (`--allow-shlib-undefined`) | `gpu/CMakeLists.txt:147-151`, `:172-174` |
| LTO / PGO | LTO on by default on both; PGO `use` when `pgo/*.gcda` exist (GCC-style flags) | `build.sh:56-62`, `:73-74`; `gpu/CMakeLists.txt:30-40` |
| Guest memory | memfd + `mmap` (Linux) vs pagefile section + placeholders (Windows) | `src/runtime_memory.c:436-461` (Linux), `:163-435` (Windows) |
| Write tracking | Signals + `mprotect` by default; **userfaultfd write-protect opt-in** (`GOW3_UFFD=1`), Linux only | `gpu/shadps4/video_core/page_manager.cpp:234-371`, `:395-409` |
| Packaging | `packaging/linux/appimage.sh` (pinned, SHA-256-checked downloads of appimagetool, runtime, python-build-standalone; bundles SDL3/FFmpeg/xxHash + Python/Tk), `AppRun` (`--play`, `--run`, `--vulkan-info`, glibc check), `build-tk-xft.sh`, `README-Linux.md` | `packaging/linux/*` |
| AppImage data | `~/.local/share/medievil-pc` (`GOW3_DATA_DIR`), launcher settings `~/.config/medievil-launcher` | `AppRun:49-56` |
| Launcher / run.py | Linux branches present: locale language, `xdg-open`, `.desktop` shortcut, process-group stop, launcher stays alive while the game runs | `launcher/medievil_launcher.py:36`, `:143-147`, `:1992-1996`, `:2104-2120`, `:2133-2188`, `:2290`; `run.py:25-49`, `:124`, `:275` |
| Unit tests | `build.sh --test` builds and runs 8 C tests on Linux; the C++ GPU tests are CMake targets for both | `build.sh:95-112`, `gpu/CMakeLists.txt:237-375` |

### 1.2 Windows-only code paths that Linux lacks [code]

Every one below is behind `_WIN32` with a POSIX branch or a stub, so none blocks a Linux build. Some are performance
fixes that Linux therefore does not get:

| Windows-only | Effect on Linux | Where |
|---|---|---|
| **M1 + "decommit keeps access"**: pool views kept across a decommit | **Linux unmaps and remaps on every pool decommit and commit.** `pool_keep_views()` returns 0 off Windows. Each change takes the address-space lock for writing and sends a TLB shootdown to every core. See L2 (5.4) | `src/runtime_memory.c:999-1003`, `:1055-1084` |
| Host-map statistics (`GOW3_HOST_MAP_STATS`) | Not available on Linux (the code sits inside the Windows host-mapping block) | `src/runtime_memory.c:200-204` within `:163-435` |
| Sampling profiler (`GOW3_SAMPLE_FILE`) | Stub on Linux; use `perf` instead | `gpu/shim/gow3_sampler.cpp:4-160` |
| Dedicated core / CPU sets, `THREAD_PRIORITY_ABOVE_NORMAL` | Not on Linux (nice values only) | `gpu/shim/gow3_threads.h:13-92` |
| Crash minidumps (`<user>\crashdumps`) | Linux: systemd-coredump (`coredumpctl`) instead | `src/probe.c:130-170`, `:799-801` |
| NVIDIA Reflex limiter | NVIDIA only; falls back to the Precise limiter on AMD/Intel, either OS | `scripts/graphics_options.py:275-283` |
| DLSS bridge (MSVC DLL) | Not built on Linux | `packaging/windows/build_dlss.sh` |
| `medievil-play.exe`, `.rc` resources, the updater | Linux uses `AppRun --play`; the Update button opens the release page | `gpu/CMakeLists.txt:197-235` |
| Research tools: `run-game.ps1`, ETW/WPR, PresentMon, nsys, ngfx | Linux counterparts: `perf`, RGP via `MESA_VK_TRACE=rgp`, MangoHud / Steam overlay | `research/tools/` |
| Linux-only, for contrast: "GPU thread us/draw" per-thread rusage | Prints on Linux, 0.00 on Windows | `amdgpu/liverpool.cpp:1468` |

### 1.3 Stale or dead pieces [code]

- `run.sh` is the God of War III script: `../CUSA01623` and `gow3-probe` (`run.sh:37`, `:58-62`). Linux runs go through
  `run.py` (AppRun `--run`). Do not use `run.sh`.
- `shell.nix` lists `gcc`, not clang, and its first comment points at `native_probe/` (GoW3 era). Today's tree does not
  build with GCC.
- `launcher/vulkan_check.py` is Bloodborne's driver picker for an AppImage that bundles Mesa. Nothing in MediEvil calls
  it. `tests/test_packaged_vulkan.py` still tests it. This AppImage uses the host's driver (`appimage.sh:160`).

### 1.4 Known Linux problems on `lab`

| Problem | Evidence | Status on `lab` |
|---|---|---|
| **Hang after the first movie (black screen, audio continues)**. `Kernel::Thread::Join` detaches a self-joining AvPlayer thread and races the game's `sceAvPlayerStop` join. "Most starts hung here", any driver | [report] upstream PR #68 (open, by dvilelaf, tested on RADV and llvmpipe) | **Not fixed.** `gpu/shim/core/libraries/kernel/threads.h:29-46` still has the self-detach. Port #68 first (GPL, credit the author) |
| AppImage bundles every library `ldd` finds (FFmpeg pulls libzstd, libexpat, liblzma, libwayland, libgbm, gnutls, Samba libraries ~150 MB). Host Mesa (RADV on the Deck) can then bind the older bundled copies | [report] #13 owner review item 2; #30 "Samba private libraries (150 MB)" | Not fixed (`appimage.sh:153-176`) |
| `appimage.sh` calls `/opt/mdeps/bin/patchelf` without `MEDIEVIL_DEPS`; libXft/fontconfig/freetype dev files needed | [report] #30 | Not fixed (`appimage.sh:146`) |
| Mesa 25.0 RADV shows a black picture; 25.3 works | [report] PR #69 | Check the Deck's Mesa version (S0) |
| Light flickers into black boxes in white-lit levels | [report] #40: Steam Deck **and** Xbox Ally X on AMD's Windows driver, so AMD-specific rather than Linux-specific | Unknown. Bloodborne sets `RADV_DEBUG=nohiz` for Polaris/Vega/APUs for black halos (`bloodborne_pc/docs/CHANGES_0.5.md:65`). The Deck is RDNA2, so this is a diagnostic only |
| Map softlock (a level does not load from the map) | [report] #50, Windows build under Proton on a Deck | Unknown |
| Shadow issues on RADV; a depth-bias change (`VK_EXT_depth_bias_control`) was split out of #13 | [report] #13 discussion | Not in upstream or `lab` |

### 1.5 What was tested, by whom

| Test | Result | Source |
|---|---|---|
| Native build + run, Fedora 44, RX 5700 XT, RADV Mesa 26.2.5, upstream 1.3.7 | Menus, gameplay, PipeWire audio, gamepad work. 25.7 FPS vs 60 on Windows, same PC and scene | [report] #30 |
| AppImage on a Steam Deck LCD, SteamOS 3.9.0 | Graveyard 13-18 FPS (Windows build under Proton: 7-13) | [report] #13 comments |
| Windows build under Proton GE 11.7, Deck LCD, 1.3.5, 720p | Graveyard 8-12 FPS, 76 ms frames; GPU 44%, CPU 58%, no thread at 100%; cutscenes steady 30 | [report] #21, #16 |
| Ubuntu 22.04 + Nix, RX 6800 XT and a Ryzen 7000 iGPU, Mesa 25.3 | Runs past the intro with the #68 fix | [report] PR #68, #69 |
| `lab` on Linux | **Never built or run** | — |

**Not verified here:** whether `lab` compiles on Linux; whether the 1.3.7 Linux fixes survived the `lab` merge in
working form (they are in the tree, `cc8da6c` is an ancestor of `lab`); the Deck's SteamOS, Mesa and glibc versions.

### 1.6 What #30 says about where Linux loses time [report]

Same PC, same dump (CUSA12982 01.02), same settings, 1080p (the full report is in upstream #30):

|  | Windows | Linux (RADV 26.2.5) |
|---|---|---|
| FPS | 60 | 25.7 |
| GPU busy per profile frame | ~4.95 ms | ~18.75 ms (3.8x) |
| "between submissions: GPU idle" | 2.85 ms | 0.09 ms |
| Host-copy wait per frame | ~1.5 ms | 8-16 ms |
| Draws / copies / write faults per frame | 870 / 90 / ~760 | identical |

- About eight passes cost 10-25x more on RADV, adding up to ~14.7 of the 18.8 ms:
  - 1080p passes with a D32S8 depth target (vs `864df900`, `2eefc6cc`, `43ac1669`);
  - 64x64 two-target RGBA16F passes (vs `f7457b58`);
  - a 120x68 pass;
  - cs `986dfb36`;
  - "image upload R8Unorm 1920x1088" at 1.24 ms.
- Most other passes cost the same on both.
- Things tried without any change: `GOW3_UFFD=1`, 8 copy threads, `FRAMES_AHEAD` 2/3, GPU clocks forced high, readback
  modes, LTO off, GCC vs clang, feedback-loop layouts off. Linux shows those layouts on, Windows off.
- The CPU waits for the GPU, so the GPU work itself is slower on RADV.
- This port's per-pass profiler (`GOW3_GPU_PROFILE=1`) is the tool to repeat on the Deck. RGP is the tool to explain it
  (step S7).
