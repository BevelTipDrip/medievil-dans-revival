# Research tools catalog (the code repo's `research/tools/`)

One line per file, from its docstring or header comment (state 2026-12-13, branch `gpu-profiling`, 111 files). The
file head holds the full usage; argparse tools also answer `--help`. Run Python tools with `py -3.14` from the code
checkout `C:\Users\Ty\MediEvil\medievil_2019_pc_port`, PowerShell scripts as
`powershell -ExecutionPolicy Bypass -File <script>` (`-Command "& '<script>' ..."` when an argument is a hashtable).
**(no docstring)**: the file has no header saying what it is. Workflows: the project skills in the code repo's
`.claude/skills/` (build-ab, frame-jitter-capture, gpu-profiling, hang-crash-capture, native-diagnostics,
renderdoc-replay). This knowledge base's own tools are in `tools/` (patchmap.py, issue2card.py, kbfm.py).

## Build and run

- `build-clang64.sh`: builds in MSYS2 CLANG64 into `out/`, log `out/build.log`; release by default,
  `$env:GOW3_BUILD='dev'` / `'both'` for the dev exe. `$env:MSYSTEM='CLANG64'; & C:\msys64\usr\bin\bash.exe -l <path>/build-clang64.sh`
- `build-pdb.sh`: lab build with PDB symbols for WinDbg in `out/gpu-pdb`. `bash research/tools/build-pdb.sh [--install]`
- `pgo-merge.sh`: merges Clang PGO raw profiles into `pgo/<platform>/medievil.profdata`. `research/tools/pgo-merge.sh [windows]`
- `run-game.ps1`: a test launch through run.py with research switches; backs up the ini, logs through tee_run.py.
  `-Tag <t> -NoStats -Dev -Labels Host|Guest -Nsys|-NsysLight|-Ngfx -Samples -Validation -Env @{...}`
- `tee_run.py`: runs a command, shows its output and writes it to a UTF-8 log plus `<log>.times`. `tee_run.py <log> <command> [args]`
- `launcher.cmd`: opens the launcher on Python 3.14 with `GOW3_UE4_BOOT_4K=1` (`rem` header).
- `toggle-ab.ps1`: A/B of one live toggle bit inside one launch, switched every `-Seconds`. `-Word 2 -Bit 1 -Seconds 20`
- `toggle-groups.ps1`: live bisect of a visual bug, optimisation groups off one at a time, beeps. `-Seconds 20 -Gap 10`
- `source_archive.py`: a release's complete source (repo + pinned submodules) as one .tar.gz. `<repo> <commit> <prefix> <out.tar.gz>`
- `ngx_probe/CMakeLists.txt`, `ngx_probe/ngx_probe.cpp`: which Vulkan extensions DLSS SR / DLSS-G need on this GPU and
  driver (plan-dlss D0); built with CMake and Visual Studio 2022 (commands in CMakeLists.txt).

## Capture (Windows; WPR, PresentMon and Nsight need an administrator shell)

- `capture-session.ps1`: one session, F6 a PresentMon recording (QPC times), F8 saves the WPR ring. `-Tag <t> [-Gpu] [-NoWpr] [-PmSeconds 60]`
- `wpr-session.ps1`: one-click WPR ring session, F8 saves (Jitter profile). `-Tag <t> [-Gpu]`
- `wpr-hotkey.ps1`: saves the WPR ring (or starts a `-Forward` recording) on a key while the game keeps focus. `-Key F8 -Tag <t> -WprProfile <wprp>!Jitter`
- `wpr-capture.ps1`: one timed whole-system WPR recording after a 5 s delay. `-Seconds 20 -Tag <t>`
- `wpr-common.ps1`: dot-sourced helpers: the trace folder through its real path (WPR rejects junctions), unique names, wpr.exe.
- `wpr-jitter.wprp`: light WPR profiles `Jitter` (switches without stacks, 1 kHz sampled stacks, DPC / ISR) and
  `JitterGpu` (+ DxgKrnl GPU events, disk I/O, hard faults).
- `presentmon-capture.ps1`: PresentMon 2.5.1 recording to `research-data\pm-<tag>.csv`. `-Tag <t> [-Seconds 30] [-Delay 10] [-Qpc]`
- `ngfx-test.ps1`: checks Nsight Graphics' command line (environment inherited, `--args` splitting) on a dummy program.
- `nsys-bisect.ps1`: finds which Nsight Systems option hangs `nsys stop`, on a dummy program. `[-Only <name>] [-NoAdmin] [-Keep]`
- `windbg.ps1`: attaches WinDbg (or `-Cdb`) to the running game with windbg-medievil.txt; never starts the game.
- `windbg-medievil.txt`: WinDbg script: symbols, first-chance AVs ignored, break at `fatal_exception` (`$$` header).
- `mouse_pan.py`: constant-rate mouse pans for camera-cadence tests, numpad * starts / stops. `mouse_pan.py [--rate 1200] [--dy 0] [--max-seconds 30]`
- `mouse_pan.bat`: runs mouse_pan.py with the given arguments (`rem` header).

## ETW / WPR analysis (xperf dumper exports; times are ETW seconds from the ETL start unless noted)

- `etw_common.py`: shared module: export, read rows, game PID, runtime load address, symbolize, `flip_to_etw`.
- `etw_export.py`: prints an ETL's span, or exports a time range to a dumper CSV. `etw_export.py <etl> [<from_s> <to_s> <out.csv>]`
- `etw_frame_threads.py`: per flip-trace frame, each busy game thread's run / ready-delay ms, stage A, DPC / ISR. `<export> <etl> <flip> <from_s> <to_s> [slow_ms 5.3]`
- `etw_thread_profile.py`: where one thread's time went per window (guest, runtime locks, runtime, system). `<export> <tid> <name>:<a>-<b> ...`
- `etw_long_waits.py`: one thread's waits over min_ms with reason, length and waker. `<export> <tid> <from_s> <to_s> [min_ms 1.0]`
- `etw_gaps.py`: the longest off-CPU stretches of chosen threads, wait reason and readier. `<dump> <tid>=<name> ... [--min-ms 20] [--top 15]`
- `etw_waits.py`: off-CPU time per second of chosen threads by wait reason, and their readiers. `<dump> <tid>=<name> ... [--seconds 10]`
- `etw_timeline.py`: per-thread on-CPU timeline around one moment (times in the export's us). `<dump> <t_us> <before_us> <after_us> <bin_us> <tid>,...`
- `etw_threads.py`: per-thread CPU of one process by module, optional top functions / time slices. `<dump> <pid> [--top 30] [--functions N]`
- `etw_stacks.py`: call stacks of one process's CPU samples. `<dump> <pid> [--through <addr>] [--depth 8] [--top 15]`
- `etw_sysfn.py`: top functions and threads of one process in a window. `<dump> <process name> <from s> <to s>`
- `etw_procs.py`: CPU per second by process (what competes with the game). `<dump>`
- `etw_locks.py`: one process's waits on kernel resources and who readied them. `<dump> <pid> [--min-ms 1] [--list 20]`
- `etw_gpu_packets.py`: DxgKrnl GPU queue packets by context in a window (JitterGpu), hardware-queue progress counts. `<export> <from_s> <to_s> [--list]`
- `etw_gpu_queue_frames.py`: per presented frame, one GPU hardware queue's executing / idle-no-work / semaphore-wait ms
  (JitterGpu, HAGS). `<export> <etl> <flip> <queue> <from_s> <to_s> [--slow MS] [--normal MS]`
- `etw_gpu_paging_frames.py`: per presented frame, OS-scheduled GPU DMA packets (paging) and their running ms. `<export> <etl> <flip> <from_s> <to_s> [--slow MS] [--normal MS]`

## Flip trace analysis (GOW3_FLIP_TRACE / `present_frame_trace=1`; times are flip-trace seconds)

- `flip_plot.py`: frame-time PNG of a range, frames over 1.15x the local median in red. `<flip> <from_s> <to_s> <out.png> [label:a-b ...]`
- `flip_slow_stages.py`: which stage makes each slow frame slow (excess over the local median). `<flip> <from_s>-<to_s> [ratio 1.25]`
- `flip_stages.py`: per-frame stage times for ranges, or around frames over 7 ms. `<flip> 441.0-446 spike:80-120`
- `flip_lows.py`: 1% / 0.1% lows per 5 s. `<flip> [stage]`
- `flip_stalls.py`: isolated single-frame stalls (> 6.5 ms between frames < 5.5 ms) per minute at the cap. `<flip> [<flip> ...]`
- `flip_toggle_ab.py`: frame times split by a live toggle's state (toggle-ab.ps1 log). `<flip> <toggle-ab log>`
- `flip_order.py`: frames shown out of order, from GOW3_STALE_DETECT's thumbnails. `<flip> [--thumbs <file>] [--from S] [--to S]`
- `camera_cadence.py`: the camera's step per frame against the game's frame time (GOW3_STALE_DETECT View buffers). `<flip> [--from S] [--to S] [--rows N]`
- `view_track.py`: UE4's camera per recorded frame (View buffers). `<flip> [--from S] [--to S] [--list N]`
- `lock_phase.py`: where the presents land in the refresh cycle (display lock's `vblank` rows). `<flip> [--window 15] [--danger-ms 0.5]`
- `wait_frames.py`: slow game frames against the guest's long waits (flip trace + GOW3_WAIT_TRACE). `<flip> <wait-trace> <from_s> <to_s> [thread main] [slow_ms 7]`

## Frame rows, stats logs and other diagnostics' files

- `frame_rows.py`: a GOW3_FRAME_ROWS file: the slowest frames beside the medians, the columns that grew. `<file> [--by frame_us|stage_b_busy_us] [--from S --to S]`
- `series.py`: one row per 5 s window of a log's GOW3_FRAME_STATS lines, and a summary. `<log> [--from N] [--to N] [--csv out.csv]`
- `sections_frames.py`: stage B sections in heavy frames (GOW3_SECTIONS=1 with GOW3_SLOW_FRAMES), from a log. `<log> [min_draws 900] [spike_ms 0.5]`
- `sections_per_draw.py`: stage B us per draw in heavy frames, to compare builds A-B-A. `<min_draws> <log> [<log> ...]`
- `toggle_ab_sections.py`: stage B us per draw split by a live toggle's state. `<log> [min_draws 1000] [word 2]`
- `texcache_series.py`: GOW3_TEXCACHE_STATS reports joined with the frame stats per 5 s window. `<log> [--every N]`
- `physx_queries.py`: summary of a GOW3_PHYSX_QUERY_STATS CSV (slow-frame tables, callers, CPU per thread). `<physx-queries-*.csv> [--from S --to S] [--kind ...]`
- `dan_trace.py`: a GOW3_DAN_TRACE dump around the stuck moment (resolves, moves, pushes). `<dump.csv> [--seconds 5 --ticks 120 --events]`
- `mutex_holders.py`: who holds the guest mutexes threads wait on (GOW3_WAIT_TRACE + GOW3_MUTEX_HOLDERS). `<wait-trace.csv> [--site guest+0x...] [--thread <name>]`

## RenderDoc (`renderdoc/`; run inside qrenderdoc: `qrenderdoc.exe --python <script>`, inputs as `RD_*` variables)

- `list_actions.py`: the actions in an event range with index count, outputs and depth target. `RD_FROM RD_TO [RD_MATCH]`
- `pass_images.py`: every render pass with its targets saved as PNG after its last action; remote replay. `RD_IMG_DIR [RD_REMOTE]`
- `find_draws.py`: draws with given index counts or vertex buffer 0 offsets. `RD_INDICES | RD_VB0`
- `shader_draws.py`: draws using given shader hashes, their textures (min / max, PNG). `RD_SHADERS RD_IMG_DIR`
- `draw_io.py`: per draw / dispatch, pipeline, shaders (with cache file), targets, state and every resource. `RD_EIDS [RD_SPV_DIR]`
- `draw_state.py`: per draw, pixel shader resources, samplers, blend / depth state, output before and after. `RD_EIDS`
- `draw_buffers.py`: a draw's pixel shader buffer bindings saved raw. `RD_SHADER | RD_EID, RD_OUT_DIR RD_PREFIX`
- `dispatch_writes.py`: per dispatch, read-write resources, constant ring ranges, group counts. `RD_EIDS`
- `buffer_writes.py`: events before an event that write a named buffer. `RD_BUFFER RD_BEFORE`
- `covering_buffers.py`: buffers covering a guest address and the events using them. `RD_ADDRESS RD_BEFORE`
- `resource_usage.py`: every use of one resource. `RD_RESOURCE`
- `resource_names.py`: resources' debug names and uses; images at a guest address. `RD_IDS [RD_ADDR]`
- `texture_formats.py`: texture formats in a capture and the view formats G-buffer draws sample (colour-space check).
- `pixel_history.py`: final colour targets saved, or one target's pixel history. `[RD_PIXEL RD_TARGET]`
- `pixel_draw_textures.py`: the draw that wrote a pixel and every texture it sampled (format, swizzle, PNG). `RD_TEX RD_X RD_Y RD_EID`
- `debug_pixel.py`: debugs a draw's pixel shader at a pixel, logging image samples / fetches. `RD_EID RD_PIXEL`
- `debug_pixel_values.py`: debugs a pixel shader at a pixel, logging every value and source line. `RD_EID RD_PIXEL`
- `disasm.py`: a shader's disassembly and its read-only buffer / constant ranges as floats. `RD_EID RD_STAGE`
- `postvs.py`: per draw, post-VS positions (spread, NaN / inf, outside the view) and vertex inputs. `RD_EIDS`
- `raw_positions.py`: a draw's vertex buffer 0 as float3 positions for the indices used. `RD_EID`
- `viewports.py`: per draw, viewports, scissors and attachment sizes. `RD_EIDS`
- `stencil.py`: stencil / depth-bounds state of draws and the depth-stencil pixel history. `RD_EIDS RD_PIXEL RD_FROM RD_TO`
- `depth_dump.py`: depth targets saved as raw float32 after an event. `RD_EID RD_TEXTURES RD_OUT_DIR`
- `save_target.py`: a draw's first colour output saved as raw texel bytes (+ .txt with size / format). `RD_EID RD_OUT`
- `save_texture.py`: a texture at an event saved as raw stored texel bytes. `RD_EID RD_RESOURCE RD_OUT`
- `shadow_usage.py`: shadow map candidates, their writers / readers and contents (PNGs).
- `lut_probe.py`: HDR grading LUT check: 32^3 LUT writers and samplers, grey diagonal as values and nits.
- `view_ub.py`: UE4 4.21 View uniform buffer decoded at given draws, raw bytes optional. `RD_EIDS [RD_UB_SIZE RD_RAW_DIR]`
- `cube_array_dump.py`: the reflection capture cubemap array's layers of one mip, written raw. `RD_MATCH RD_MIP RD_OUT_BIN`
- `cube_array_sheet.py`: plain Python: two cube_array_dump.py dumps side by side as a PNG. `<a.bin> <b.bin> <size> <out.png> [layers]`
- `spv_cache_scan.py`: plain Python: the shaders in the port's shader cache folder (model, sizes, time). `<cache dir> [--all]`
- `trigger_capture.py`: triggers a capture in a game under renderdoccmd elsewhere (the Deck, SSH tunnel). `RD_HOST RD_FRAMES RD_OUT`

## Steam Deck

- `deck.sh`: the Deck test loop over SSH from Git Bash (status, deploy, env, toggle, ab, steps, pull, trace, frames,
  power, threads, clocks, ini, mem, checks, ...); never launches the game. `deck.sh <command> [args]`
- `deck-cpu-clocks.sh`: per-core CPU clock settings (amd-pstate-epp) on the Deck, run with sudo. `sudo ~/MediEvil/deck-cpu-clocks.sh show|save|perf|...`
- `deck-power-state.sh`: the Deck's power management as found (no root); run by deck.sh `status` / `steps`.
- `apu_trace.py`: on the Deck: APU clocks / power and the game's threads' CPU every few ms beside a run. `python3 apu_trace.py [--seconds 60] [--interval 4]`
- `deck_summary.py`: per-window and per-toggle-state summary of a GOW3_FRAME_STATS log (deck.sh summary). `<log> [--min-draws 1000] [--windows]`
- `frame_clocks.py`: frame times beside APU clocks and power, frame by frame (deck.sh frames). `FLIP.csv APU.csv [--skip S] [--seconds S]`
- `state_power.py`: power and CPU time by toggle state (deck.sh power). `APU.csv STEPS.txt [--flip FLIP.csv] [--skip 3]`

## Other

- `patchmap.py`: stub: runs this knowledge base's `tools/patchmap.py` with the same arguments against the checkout.
- `issue2card.py`: GitHub issues from the launcher's report forms into the work queue (needs gh). `list | show N | queue N`
- `uasset_props.py`: tagged properties of a cooked UE4 4.21 asset from the game's paks. `py -3.14 -I research/tools/uasset_props.py <game dir> <asset.uasset> [class ...]`
- `meter/measure_patches.py`: colorimeter readings (ArgyllCMS spotread) of test patches from the game or a desktop window. `--target game|desktop --sequence sdr-grey`
- `models/dt_bank_vrr_sim.py`: model of the VRR time step (raw, whole-period bank, smoothed bank) at a 237 cap. `[--jitter-ms 0.5] [--kp 16] [--ki 128]`
- `models/dt_bank_vrr_counterfactual.py`: on a real run, on-screen speed as it was vs with the smoothed bank (pan windows hard-coded). `<flip> <pm.csv>`
- `ghidra/DecompileAt.java`: headless Ghidra: decompiles the functions at eboot offsets, lists references. `-postScript DecompileAt.java <hex offsets>`
- `ghidra/DisasmAround.java`: headless Ghidra: disassembles around eboot offsets. `-postScript DisasmAround.java <offset> [before after]`
- `ue4_kismet/README.md`: what the three helpers below are (camera DeltaTime study, 2026-12-02); scratch quality, hard-coded paths.
- `ue4_kismet/kis.py`: minimal UE4 4.21 Kismet bytecode disassembler for cooked packages (one-line docstring).
- `ue4_kismet/dis.py` **(no docstring)**: capstone disassembly of `out/eboot.elf` at an image offset (README). `dis.py <hex addr> <hex size>`
- `ue4_kismet/scan.py` **(no docstring)**: scans every umap in the paks for a property name (README; the name is in the code).
