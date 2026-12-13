# Docs index

Every doc in `docs/` with a one-line purpose and the date of its last change (the last commit that touched the file;
for the docs split into sections on 2026-12-13, the last change before the split). Made 2026-12-13 from the index of
the old [START-HERE.md](START-HERE.md); the history from that page that is not elsewhere is kept at the end. Plans,
studies and reviews are written as logs: later sections can overturn earlier ones; cards (`../patches/`) and issue
records (`../issues/`) are canonical. Run data: [data/](data/) ([README](data/README.md)).

## Entry, rules and reference

| Doc | Purpose | Last change |
|---|---|---|
| [HOW-DOCS-WORK.md](HOW-DOCS-WORK.md) | **Read first:** where each kind of knowledge lives, which source wins, the hooks, the writing rules | 2026-12-13 |
| [START-HERE.md](START-HERE.md) | Entry point: reading order, where things are, current state as pointers, working rules | 2026-12-13 |
| [docs-index.md](docs-index.md) | This index | 2026-12-13 |
| [building-and-tools.md](building-and-tools.md) | Toolchain, build, run, profiling, paths | 2026-11-22 |
| [gpu-threading-reference.md](gpu-threading-reference.md) | Invariants, symptoms, things not to retry: scheduler / recording / submit | 2026-10-18 |
| [pr-checklist.md](pr-checklist.md) | The bar for anything proposed upstream (scope, code, proof, commits) | 2026-10-18 |
| [pr-crash-dump.md](pr-crash-dump.md) | Windows: write a minidump when the runtime reports a fatal fault | 2026-10-18 |
| [pr-template.md](pr-template.md) | Copy to `pr-<topic>.md` per PR; becomes the PR description | 2026-10-18 |
| [repo-boundaries.md](repo-boundaries.md) | Remotes, branches, what may be pushed or copied | 2026-11-30 |
| [tools-catalog.md](tools-catalog.md) | The research tools (the code repo's `research/tools/`): what each is for and how to run it | 2026-12-13 |
| [upscaler-reference.md](upscaler-reference.md) | Invariants, symptoms, things not to retry: MV / FSR / DLSS / FG | 2026-10-18 |

## Work queue and plans

| Doc | Purpose | Last change |
|---|---|---|
| [plan-0102.md](plan-0102.md) | MediEvil 01.02 (the US update) on `lab` (2026-10-31) | 2026-11-02 |
| [plan-baseline-issues.md](plan-baseline-issues.md) | Run 1 findings (2026-10-18): menu navigation (I1), frame pacing (I2), crashes (C1, H1, S1), visual issues (V1-V3); tests (index; 14 sections in `plan-baseline-issues/`) | 2026-11-17 |
| [plan-dev-toolkit.md](plan-dev-toolkit.md) | Dev toolkit for players' bug reports (branch `dev-toolkit`, 2026-12-03): WPR / PresentMon / RenderDoc presets in the launcher, package sizes, upload (Cloudflare R2 + Worker), Discord notifications | 2026-12-13 |
| [plan-dlss.md](plan-dlss.md) | DLSS SR inputs, DLSS FG via NGX Vulkan | 2026-11-08 |
| [plan-frame-pacing.md](plan-frame-pacing.md) | Frame pacing (I2): stage B's waits and syscalls: leads R / C / F, the stages run log, the cpu-osc-1 trace and N-runs (2026-10-18 to 10-30) (index; 6 sections in `plan-frame-pacing/`) | 2026-10-30 |
| [plan-fsr-frame-generation.md](plan-fsr-frame-generation.md) | FSR 3 frame generation | 2026-10-18 |
| [plan-fsr.md](plan-fsr.md) | FSR 3.x / 4.x in place of UE4's TAA: what exists, outside research, steps (F1 built on branch `fsr`) | 2026-11-14 |
| [plan-gpu-profiling.md](plan-gpu-profiling.md) | Where the 1 % / 0.1 % lows go (branch `gpu-profiling`): Nsight Systems / GPU Trace runs at the cap, debug labels on the port's transfers and barriers (`GOW3_VK_HOST_MARKERS`, dev build), `run-game.ps1 -Dev -Labels` | 2026-12-10 |
| [plan-gpu-threading.md](plan-gpu-threading.md) | Port the Bloodborne port's 0.3+ performance work (threading, waits, memory), ranked | 2026-10-18 |
| [plan-graphics-settings.md](plan-graphics-settings.md) | Graphics quality and the individual graphics settings in sync | 2026-11-08 |
| [plan-hdr-final.md](plan-hdr-final.md) | The final HDR implementation (v2.4.1, branch `hdr-final` from copy-fault-trace): our tonemapper pass, per-area curve values, steps and progress | 2026-11-22 |
| [plan-hdr-sdr-match.md](plan-hdr-sdr-match.md) | HDR that keeps the SDR look: our own grading LUT and UI composite (design 2026-11-17; steps 1 and 2 run, H24-H31) | 2026-11-22 |
| [plan-linux-deck.md](plan-linux-deck.md) | Linux build and the Steam Deck: plan, then the Deck run log from 2026-11-03 (native runs, U5 gates, A/Bs, presets, cuts) (index; 63 sections in `plan-linux-deck/`) | 2026-11-08 |
| [plan-live-switches.md](plan-live-switches.md) | Graphics settings switched live in the in-game menu: mechanism, done, next | 2026-11-05 |
| [plan-meter-measurement.md](plan-meter-measurement.md) | Measuring the game's output with the user's colorimeter (plan, 2026-11-17, not built) | 2026-11-22 |
| [plan-queue-v2.4.2.md](plan-queue-v2.4.2.md) | The v2.4.2 queue (2026-11-22): work after v2.4.1; fog controls first | 2026-11-22 |
| [plan-roadmap.md](plan-roadmap.md) | The first working plan (2026-10-18): rule, order, Progress table. History: the work queue sets the order since 2026-10-30 | 2026-10-18 |
| [plan-settings-menu.md](plan-settings-menu.md) | The settings menu in the game's look, usable with a pad alone (branch `menu-redesign`): design, controls, T-SM1-T-SM3; section 9: the tabs reorganised (2026-11-13) (index; 10 sections in `plan-settings-menu/`) | 2026-11-13 |
| [plan-stage-b-split.md](plan-stage-b-split.md) | Stage B across threads: profile T-P3, code map, options, and the run log T-W1 to T-HZ4 / T-F / T-P (2026-10-19 to 10-25) (index; 21 sections in `plan-stage-b-split/`) | 2026-10-25 |
| [plan-ue4-motion-vectors.md](plan-ue4-motion-vectors.md) | Real UE4 motion vectors, depth, jitter, camera | 2026-11-09 |
| [plan-upstream-merge.md](plan-upstream-merge.md) | Upstream 1.3.3-1.3.5 vs `lab`: overlaps, conflict resolutions, merge test, next work items | 2026-10-19 |
| [plan-work-queue.md](plan-work-queue.md) | **The to-do list:** the user's order (current order on top), pending fixes, items found on the way | 2026-12-13 |

## Designs and implementations

| Doc | Purpose | Last change |
|---|---|---|
| [design-display-lock.md](design-display-lock.md) | Display-locked pacing (fixed refresh) | 2026-12-02 |
| [design-dt-bank-vrr.md](design-dt-bank-vrr.md) | Even camera motion under VRR (237 cap, G-Sync): a smoothed DeltaTime bank (`GOW3_DT_BANK=2`), on-screen speed from PresentMon's displayed times, the before / after runs | 2026-12-05 |
| [design-gtsync2-flip-sync.md](design-gtsync2-flip-sync.md) | R.GTSyncType=2 above 60 Hz: design (branch gtsync2-flip-sync, 2026-12-03) | 2026-12-13 |
| [design-stale-read-detector.md](design-stale-read-detector.md) | Stale-read detector (frames shown out of order, issue #5) | 2026-12-01 |
| [design-u5-deck-memory.md](design-u5-deck-memory.md) | U5 on the Deck: guest memory as GPU-visible memory, buffers read in place | 2026-11-03 |
| [impl-cpu-waste.md](impl-cpu-waste.md) | Deck CPU waste: stage A's hybrid drain wait (`GOW3_DRAIN_HYBRID=1`), the game thread's nav-path purge without fences (`GOW3_NAV_PURGE_NOFENCE=1`), every spin site; Deck A/B | 2026-11-05 |
| [impl-deck-build-sched-pool.md](impl-deck-build-sched-pool.md) | Deck build flavour, scheduling switches, guest pool prefill (2026-11-04) | 2026-11-04 |
| [impl-deck-cpu-bundle.md](impl-deck-cpu-bundle.md) | Deck CPU bundle (D1, D2, recorder lean mode) (2026-11-04) | 2026-11-05 |
| [impl-decode-pacing.md](impl-decode-pacing.md) | Decode pacing under the copy model (`GOW3_DECODE_PACING=1`) | 2026-11-04 |
| [impl-draw-reduction.md](impl-draw-reduction.md) | Draw reduction for the Deck (HZB size patch, N0 draw classes) (2026-11-04) | 2026-11-04 |
| [impl-fork-ports.md](impl-fork-ports.md) | Fork ports: three upstream PRs on branch `fork-ports` | 2026-11-12 |
| [impl-gpu-ordered-fences.md](impl-gpu-ordered-fences.md) | GPU-ordered fences under the copy model (U5-2, `GOW3_GPU_FENCES=1`) | 2026-11-03 |
| [impl-live-render-scale.md](impl-live-render-scale.md) | Render scale live in 1% steps (menu slider, launcher box): mechanism, live range, what stays restart-only, Deck test | 2026-11-04 |
| [impl-stage-a-decode.md](impl-stage-a-decode.md) | Stage A per packet (Deck): backing copies without the table lock (A1), pending-write page filter (A2), paired register checksum (A3); why stage B waits on stage A; Deck A/B | 2026-11-07 |
| [impl-stage-b-bundle-2.md](impl-stage-b-bundle-2.md) | Stage B bundle 2 (C5, D4, D5, #4, #6) (2026-11-04) | 2026-11-04 |
| [impl-stage-b-per-draw-2.md](impl-stage-b-per-draw-2.md) | Stage B per draw, round 2: residency bitmap (R2), no-image texture binds (T1), wide texture-set memo (T2), region cache index (R1); one-launch Deck A/B | 2026-11-05 |
| [impl-texset-index.md](impl-texset-index.md) | Texture-set memo in a compact layout, stage B task sections and sleep ms by site; Deck A/B | 2026-11-04 |
| [impl-u2-direct-arena-writes.md](impl-u2-direct-arena-writes.md) | U2: direct arena writes (implementation, 2026-11-04) | 2026-11-04 |

## Studies and research

| Doc | Purpose | Last change |
|---|---|---|
| [research-dxgi-layer-2026-11-29.md](research-dxgi-layer-2026-11-29.md) | NVIDIA's DXGI-layered Vulkan present path: modes, cost, pacing tools, priority, settings (P20 research, 2026-11-29) | 2026-11-29 |
| [study-bloodborne-07-memory.md](study-bloodborne-07-memory.md) | Bloodborne 0.7's "one memory model", and what ports to `deck-lab` (index; 7 sections in `study-bloodborne-07-memory/`) | 2026-11-03 |
| [study-boot-resolution.md](study-boot-resolution.md) | Booting MediEvil at any output resolution | 2026-10-25 |
| [study-camera-dt-path.md](study-camera-dt-path.md) | How DeltaTime reaches the camera in player-controlled play (issue #5, 2026-12-02) | 2026-12-02 |
| [study-camera-moves.md](study-camera-moves.md) | Every automatic camera move per area class (free, fixed, spline, boss), and the live switches built from it (menu Controls tab, 2026-11-11) | 2026-11-11 |
| [study-compiler-optimizations.md](study-compiler-optimizations.md) | Compiler-level options left: clang PGO broken and how to fix it, x86-64-v3, atrac9 LTO, OpenTuner rejected, ranked candidates | 2026-11-16 |
| [study-compute-reordering.md](study-compute-reordering.md) | Reordering / batching the game's compute dispatches against its draws (2026-12-06) | 2026-12-06 |
| [study-dan-stuck-p19.md](study-dan-stuck-p19.md) | Dan stuck in level geometry at 237 FPS (P19, 2026-11-26) (index; 16 sections in `study-dan-stuck-p19/`) | 2026-11-27 |
| [study-debug-menu-automation.md](study-debug-menu-automation.md) | The debug menu, UE4 facilities and an automated benchmark (2026-11-24) | 2026-11-24 |
| [study-deck-apu-deep-dive.md](study-deck-apu-deep-dive.md) | The Deck's APU and Linux platform, in depth, for stage B (index; 8 sections in `study-deck-apu-deep-dive/`) | 2026-11-04 |
| [study-deck-build-optimization.md](study-deck-build-optimization.md) | Compiler, linker and build-level optimisation of the Linux build for the Steam Deck (2026-11-04) | 2026-11-04 |
| [study-deck-memory-budget.md](study-deck-memory-budget.md) | The Steam Deck's memory budget (spending RAM to cut CPU, stutter and loading) | 2026-11-04 |
| [study-deck-other-threads.md](study-deck-other-threads.md) | CPU of the non-GPU threads on the Steam Deck, and what the port can cut | 2026-11-05 |
| [study-deck-patch-audit.md](study-deck-patch-audit.md) | Every performance patch, audited for the Steam Deck and slower hardware (2026-11-04) (index; 6 sections in `study-deck-patch-audit/`) | 2026-11-04 |
| [study-deck-platform-optimization.md](study-deck-platform-optimization.md) | Steam Deck platform optimisation (kernel, RADV, power, gamescope, build) | 2026-11-04 |
| [study-deck-rescore-rejected.md](study-deck-rescore-rejected.md) | The stage B / CPU ideas never shipped, re-scored for the Steam Deck (2026-11-04) | 2026-11-07 |
| [study-delta-time-alternation.md](study-delta-time-alternation.md) | Why the camera's step can alternate ~2:1 per frame at an even 60 (issue #5, 2026-12-02) | 2026-12-02 |
| [study-early-display-release.md](study-early-display-release.md) | Releasing a display buffer's VO label earlier (effective triple buffering) | 2026-11-25 |
| [study-eop-wait-site.md](study-eop-wait-site.md) | What the per-frame EOP wait at guest+0x68af47 protects, and whether early signalling stays safe with in-place reads | 2026-11-04 |
| [study-fence-waits.md](study-fence-waits.md) | Where the game waits on GPU work, and what GPU-ordered fences would cost on the Deck | 2026-11-03 |
| [study-fog.md](study-fog.md) | The game's fog: per level, where its values reach the GPU, cvars, the plan for fog density / brightness / glow controls (v2.4.2) | 2026-11-22 |
| [study-fork-spacepepperoni.md](study-fork-spacepepperoni.md) | spacepepperoni's Linux / Steam Deck fork, and what `lab` should take from it (index; 7 sections in `study-fork-spacepepperoni/`) | 2026-11-03 |
| [study-forks-survey.md](study-forks-survey.md) | Every fork of the upstream port, and what `lab` / `deck-lab` should take from them (index; 11 sections in `study-forks-survey/`) | 2026-11-30 |
| [study-frame-cost-2026-10-29.md](study-frame-cost-2026-10-29.md) | Where heavy frames lose time (2026-10-29) | 2026-11-14 |
| [study-glyphs.md](study-glyphs.md) | Xbox and keyboard button prompts (glyphs) | 2026-11-11 |
| [study-grain-grinder-pushables-fix.md](study-grain-grinder-pushables-fix.md) | Exact fixes for the Grain Grinder pull and the slow pushables at high FPS (2026-11-26) | 2026-11-26 |
| [study-guest-memory-direct.md](study-guest-memory-direct.md) | Could the GPU use guest memory directly (no VRAM copy)? | 2026-10-20 |
| [study-hdr.md](study-hdr.md) | HDR research (2026-11-17): the game's UE4 HDR10 path and its cvars, what the presenter lacked, routes A (game HDR10) / B (port SDR->HDR), the runs (index; 8 sections in `study-hdr/`) | 2026-11-22 |
| [study-heavy-frame-map.md](study-heavy-frame-map.md) | Heavy-view frame map (2026-10-21) | 2026-10-21 |
| [study-hzb-double-buffer.md](study-hzb-double-buffer.md) | Double-buffered HZB occlusion results | 2026-10-20 |
| [study-intro-movie.md](study-intro-movie.md) | Why the intro movie is never stopped | 2026-10-26 |
| [study-light-grid-scale.md](study-light-grid-scale.md) | Dan's Crypt water at effects resolution below 100: UE4's light grid lookup | 2026-11-10 |
| [study-live-settings.md](study-live-settings.md) | Which restart-only settings can become live | 2026-11-04 |
| [study-live-switches.md](study-live-switches.md) | What can be switched live and what needs a restart; cvar objects in the 01.00 eboot | 2026-11-05 |
| [study-menu-static-binds.md](study-menu-static-binds.md) | The game's menus keep their buttons while gameplay binds are custom (2026-11-13) (index; 12 sections in `study-menu-static-binds/`) | 2026-11-13 |
| [study-mgs2-temporal-for-ue4.md](study-mgs2-temporal-for-ue4.md) | What the MGS2 temporal work gives MediEvil (UE4), and a revised DLSS / FSR / FG plan | 2026-11-14 |
| [study-mouse-input.md](study-mouse-input.md) | Raw mouse camera and mouse menus (2026-11-03) (index; 11 sections in `study-mouse-input/`) | 2026-11-11 |
| [study-native-render-paths.md](study-native-render-paths.md) | Native render paths, or "cutting out the middle man" (2026-11-04) | 2026-11-04 |
| [study-npc-tick-rate.md](study-npc-tick-rate.md) | NPC / AI / movement tick rate at 237 FPS (2026-11-25) | 2026-11-25 |
| [study-p20-60fps-pacing.md](study-p20-60fps-pacing.md) | P20: uneven frame pacing at a 60 FPS cap (Windows, NVIDIA, 240 Hz VRR QD-OLED): questions Q1-Q7, then runs A1 to R2b (2026-11-28/29) (index; 29 sections in `study-p20-60fps-pacing/`) | 2026-11-29 |
| [study-p8-history.md](study-p8-history.md) | P8 history (guest write faults that need no GPU work drain the draw pipe) | 2026-12-13 |
| [study-particle-fixed-step.md](study-particle-fixed-step.md) | The single GPU particle pass's torch / crypt floor bug: what FixDeltaSeconds changes, the opt-in patch, flip guard and diagnostic, the test | 2026-11-05 |
| [study-pc-settings-entry.md](study-pc-settings-entry.md) | How the game's Options and pause menus are built; "PC Settings" in the pause menu (built 2026-11-12, T-PC1) and the Options-menu row still to do | 2026-11-12 |
| [study-perf-deepdive-20261123.md](study-perf-deepdive-20261123.md) | Performance deep dive after the HDR work: the SDR gap to the 11-15 best run, measurements and next runs, ranked improvements | 2026-11-23 |
| [study-physics-ai-tick.md](study-physics-ai-tick.md) | Physics, AI and collision ticks at 237 FPS (2026-11-25) | 2026-11-25 |
| [study-s1-boot-crash.md](study-s1-boot-crash.md) | S1, the start-up crash in `pthread_mutex_lock` | 2026-11-25 |
| [study-save-slots.md](study-save-slots.md) | Save slots: why a save went into another slot | 2026-11-10 |
| [study-stage-b-native.md](study-stage-b-native.md) | Native / HLE work to unload stage B (2026-10-20) | 2026-10-20 |
| [study-stage-b-per-draw.md](study-stage-b-per-draw.md) | Stage B's CPU cost per draw, for the Steam Deck (2026-11-04) | 2026-11-05 |
| [study-sv-critical-path.md](study-sv-critical-path.md) | Sleeping Village critical path per frame, run 5 (2026-11-25) | 2026-11-25 |
| [study-sv-gpu-gaps.md](study-sv-gpu-gaps.md) | Sleeping Village GPU gaps per frame, run 6 (2026-11-25) | 2026-11-25 |
| [study-sv-hit-effects.md](study-sv-hit-effects.md) | What the Sleeping Village's wall swinging costs (PhysX query stats v2, 2026-11-26) | 2026-11-26 |
| [study-sv-hotspots.md](study-sv-hotspots.md) | Sleeping Village hotspots, flat vs wave (2026-11-25) | 2026-11-25 |
| [study-sv-vs-other-level.md](study-sv-vs-other-level.md) | Sleeping Village game-thread cost against another level (2026-11-25) | 2026-11-25 |
| [study-sword-hit-effects.md](study-sword-hit-effects.md) | Why one sword swing at a wall makes dozens of hit effects, and a de-duplication patch | 2026-11-26 |
| [study-taau-frame-map.md](study-taau-frame-map.md) | Frame map under temporal upsampling (step U0 of the DLSS / FSR plan) | 2026-11-14 |
| [study-tooling-off-cost.md](study-tooling-off-cost.md) | What every log, trace and stats path costs when switched off: unconditional counters, shared cache lines, the `GOW3_DEV_TOOLS` release-build plan and the user's decisions | 2026-11-17 |
| [study-ue4-draw-reduction.md](study-ue4-draw-reduction.md) | UE 4.21 ways to cut draws (and GPU work) on the Steam Deck | 2026-11-04 |
| [study-ue4-frame-sync-cvars.md](study-ue4-frame-sync-cvars.md) | UE4 frame-sync settings and periodic work (issue #5 follow-up, 2026-12-03) | 2026-12-03 |
| [study-upstream-commits.md](study-upstream-commits.md) | Upstream commits since our fork (1.3.3-1.3.7) vs `lab` | 2026-10-25 |
| [study-vrr-present-pacing.md](study-vrr-present-pacing.md) | Frame pacing under G-Sync / VRR, and where it goes in this pipeline | 2026-11-25 |
| [study-wwise-per-frame.md](study-wwise-per-frame.md) | What the Wwise integration does every frame, and how to run it at a fixed rate (2026-11-26) | 2026-11-26 |
| [study-wwise-stereo-mix.md](study-wwise-stereo-mix.md) | Can Wwise mix in stereo on the Steam Deck to cut `AK::EventManager`'s CPU? | 2026-11-05 |

## Reviews, inventories and notes

| Doc | Purpose | Last change |
|---|---|---|
| [fix-inventory.md](fix-inventory.md) | Which fixes are meaningful and novel (ours) vs derived (Bloodborne, upstream), for other ports (2026-11-02) (index; 12 sections in `fix-inventory/`) | 2026-11-07 |
| [notes-ue4-cvars-framedsc.md](notes-ue4-cvars-framedsc.md) | UE4 console variables: the framedsc list against this build (2026-11-21) | 2026-11-22 |
| [notes-ue421-lut-builder-map.md](notes-ue421-lut-builder-map.md) | MediEvil combine-LUT builder (fs a4152b3be93c832a) and UI LUT builder (fs c401ca35ab81eb39): stage map | 2026-11-22 |
| [patches-and-pr-proposal.md](patches-and-pr-proposal.md) | Confirmed fixes on `lab` with evidence, and proposed upstream PRs (2026-10-19) (index; 7 sections in `patches-and-pr-proposal/`) | 2026-10-26 |
| [review-active-patches-20261124.md](review-active-patches-20261124.md) | The active patches the user can toggle (2026-11-24) | 2026-11-24 |
| [review-perf-changes-20261124.md](review-perf-changes-20261124.md) | Performance changes P1, P2, P4, P5, P6 (2026-11-24) | 2026-11-24 |
| [review-unacted-perf-items-20261124.md](review-unacted-perf-items-20261124.md) | Performance items from 2026-11-14 to 11-18 that were never acted on (2026-11-24, static) | 2026-11-24 |

## Handoffs (history)

| Doc | Purpose | Last change |
|---|---|---|
| [handoff-2026-10-18.md](handoff-2026-10-18.md) | Handoff 2026-10-18: setup and research (history) | 2026-10-18 |
| [handoff-2026-11-07-patch-map.md](handoff-2026-11-07-patch-map.md) | Handoff 2026-11-07: the patch map built (history) | 2026-11-07 |

## From the old START-HERE (history, kept 2026-12-13)

START-HERE was rewritten as a short entry point on 2026-12-13. What it held that is not elsewhere follows, unchanged
except for this note; statements in it are as of the dates given and several are overturned (2026-12-13: the working
branch is no longer `lab`; `deck-lab` is the default and release branch; research lives in the `kb` branch; for what
is on and off today read the cards).

### Knobs and triggers

Environment variables and settings already in the port that this work uses (full lists in the port's own docs):

| Knob | What |
|---|---|
| `GOW3_GAME_DIR` | Game folder or .pkg for `run.py` |
| `GOW3_FRAME_STATS` | Per-frame stage timings |
| `GOW3_SAMPLE_FILE=<prefix>` | Sampling profiler for GPU threads; `scripts/symbolize_samples.py` |
| `GOW3_CAPTURE_TRIGGER` | Frame capture (for mapping the UE4 frame) |
| `GOW3_FRAME_DUMP_TRIGGER` / `GOW3_DUMP_DIR` | Dump guest display buffer and presented image |
| `GOW3_DRAW_PIPE` | Two-stage draw pipeline (auto at 8+ threads) |
| `GOW3_VK_RECORD_THREAD` | The single Vulkan recorder thread (0 = off) |
| `GOW3_ASYNC_SHADERS` | Async shader recompile / pipeline creation |
| `GOW3_UPSCALER` | Temporal upscaler; `none` for MediEvil today (`scripts/game_profiles.py:9-16`) |
| `GOW3_DLSS` | DLSS bridge on/off |

### Rules as written there (2026-10-18 to 2026-11-30)

The current working rules are in [START-HERE.md](START-HERE.md) and the user's memory; these are the details it
carried.

- **Every game launch needs the user's explicit go for that launch.** Ask before closing the game.
  One change per launch.
- **Never push or tag without asking.** `origin` is the user's repo (BevelTipDrip/medievil-dans-revival; detached from upstream's fork network and renamed
  from medievil_2019_pc_port on 2026-11-30); `deck-lab`
  may be pushed there. `upstream` is bc160201983/medievil_2019_pc_port: never push to it.
- Never roll back or delete work without asking.
- Never touch the save folder. Back up `medievil.ini` before editing it.
- **Line endings** (2026-11-14, `.gitattributes`): the repository stores LF; git converts on `git add`, so an editor
  writing CRLF no longer flips files in commits. `*.cmd` / `*.bat` check out CRLF; `research/docs/data/**` and
  `gpu/third_party/half/**` are byte-for-byte. Merging a branch made before the normalization commit (37f701e):
  `git merge -X renormalize <branch>`. `git config blame.ignoreRevsFile .git-blame-ignore-revs` once per clone.
  Untracked files are not covered: edit `medievil.ini` byte-safely (never Git Bash `sed -i`, which strips its CRs).
- `C:\Users\Ty\MGS2-Lab` is **read only** (reference for the FSR FG / DLSS / DLSS FG work).
- `bloodborne_pc\` is a reference repo. It is GPL-2.0 like this port, so its code may be ported, with the
  Bloodborne commit hash in the commit message.
- Check in instead of assuming. Confirm screenshots with the user before concluding.
- **"Verified" means the user confirmed it in game** (quote them). A log line or number goes with it.

- **Anything for upstream goes through [pr-checklist.md](pr-checklist.md)** and its `pr-<topic>.md` record: one
  change per PR, clean coherent code, proof of what it does, how, and how it fits. The user reads it before any push.

- **Commit freely on `lab`** (the user, 2026-10-18): one commit per change, message says why, ends with the
  attribution line. `lab` stays local. Pushing anything still needs the user's go.

Open: a private remote for `lab` is not decided yet.

### Current state table (last fully updated 2026-10-18; rows dated 2026-10-21 to 2026-11-16)

**Stale in places.** For what is on and off today use the patch map ([INDEX.md](../patches/INDEX.md): status and
Windows / Deck defaults per patch, checked against the code 2026-11-07). The Deck work since 2026-11-03 is on branch
`deck-lab` and in [plan-linux-deck.md](plan-linux-deck.md).

| Area | State |
|---|---|
| Repo | `783b25a` (MediEvil 1.3.2), 6 submodules. Remotes: `origin` = the user's fork BevelTipDrip/medievil-dans-revival (public), `upstream` = bc160201983 (fetch only). Working branch `lab` (local only); `main` = upstream. `research/` not committed yet. See [repo-boundaries.md](repo-boundaries.md). |
| Toolchain | MSYS2 CLANG64 installed with the README package list (clang 23.1.3, cmake 4.4.4, ninja 1.13.2). Python 3.14 has pillow + cryptography. |
| Build | `lab` on the fork (`origin`, BevelTipDrip); **since 2026-10-30 `lab` includes upstream 1.3.8** (merged on `merge-1.3.8`, tested: no regression, N-27; [plan-work-queue.md](plan-work-queue.md) item 1); game 01.00, and 01.02 merged at `E:\MediEvil\CUSA11227-0102` with every hook mapped (2026-10-31, [plan-0102.md](plan-0102.md); played by the user since, the best performance so far; effect issues V3 resolved 2026-11-01: single particle pass off by default, "GPU particle bounds" patch), built with `research/tools/build-clang64.sh` / the scratch `build-medievil.sh` (since 2026-11-16 the release build by default, `out/medievil-runtime.exe`; `GOW3_BUILD=dev` or `both` also builds `out/medievil-runtime-dev.exe` with the diagnostics: LANDMINES 8c, card `tooling/dev-tools-build`); run in game daily. GPU: RTX 4090 + 7800X3D. |
| Game | **CUSA11227 01.00, unpacked at `C:\Users\Ty\MediEvil\Game Files\CUSA11227`** (from `Game Files\MediEvil-CUSA11227_V0100.pkg`, 2026-10-18). `eboot.bin` sha256 `a7e976d1…3b828` = **exactly the build the port's patches and addresses were checked against.** Not launched yet. (Earlier, wrong file: `MediEvil [BASE][UPDATE 1.02][CUSA42759].pkg`, unpacked then deleted at the user's request, is the **1998 PS1 MediEvil** in Sony's PS1 emulator (PS Plus Classics: `data\*.bin` disc images, `config-title.txt` emulator flags, 4.4 MB `eboot.bin`), not the 2019 UE4 remake.) Version notes for other builds: 4K pool patch is 01.00 + sha256 gated (`scripts/patches.py:72`); **native output modes use a fixed 01.00 address with no check** (`src/runtime_extra.c:560-583`); Blueprint edits are byte-pattern checked (`scripts/ue4_override.py:241-295`); profiles keyed by title ID (`scripts/game_profiles.py`); SSE4a sites irrelevant (Ryzen 7 7800X3D). |
| Capped play | **State 2026-10-25** ([plan-stage-b-split.md](plan-stage-b-split.md) T-F13 to T-F27): **default limiter NVIDIA Reflex (VK_NV_low_latency2, driver-paced, sleep before the present), VSync on, frame limit "Auto: below half refresh" (119 on 240 Hz), tick 960 + precise tick, presents on the vblank thread**: steady frame times without RTSS, no OLED VRR flicker (a cap exactly at half refresh flickers). Launcher > Performance: Frame limiter (Reflex / Precise / Standard), Frame rate limit (Auto below refresh = Reflex rule). |
| Fights / render passes | **State 2026-10-25** (details: [plan-stage-b-split.md](plan-stage-b-split.md) T-F1 to T-F7): kills' effects ended and reopened the render pass ~100 times a frame for depth barriers (read-only depth recorded as written; layout flips to sample depth), saturating stage B (92-97%). Fixed, default (Performance patches > "Fewer render pass breaks"): fight at a 120 cap 1% / 0.1% lows 119.7 / 117.4, no frame over 10 ms, no GPU usage spikes. Tools: `GOW3_PERF_DIAG=1` (pass ends, switches, same-target reopens, barriers that end a pass), `GOW3_SLOW_FRAMES`, `GOW3_GPU_PROFILE` (fixed), flip trace `gpu_ready`. |
| Frame pacing / caps | **State 2026-10-23** (details: [plan-stage-b-split.md](plan-stage-b-split.md) T-L2 to T-P120, [study-vrr-present-pacing.md](study-vrr-present-pacing.md)): **a cap holds when the tick is the cap.** T-P120 (launcher > Performance > Presentation: tick 120, precise vblank tick, present on the vblank thread, present mode Immediate): flat graph, 1% lows 118-119 at 4K native Ultra, G-Sync on or off; tick 165: 0.1% lows > 150 in the heaviest area. The 480 Hz tick + present-side limiter (default above 60 FPS) and external caps gave ~100 FPS lows. Next: trace T-P120, find the essential settings (one off per launch), make "tick = cap" the capped mode. Rejected: DXGI vblank lock under G-Sync, present-wait display times (no information on NVIDIA). |
| GPU threading / perf | **State 2026-10-21** (details: [plan-stage-b-split.md](plan-stage-b-split.md) T-HZ4-T-P5, [study-heavy-frame-map.md](study-heavy-frame-map.md)): 4K native, console quality. The user, T-P5 (no diagnostics): "quite good, the best it's been", panning included. Defaults: HZB occlusion through the runtime remap (no GPU wait) + buffered queries; S2 small buffers from VRAM; texture-set memo by region stamps, two-way; `r.DBuffer=0` + `r.EarlyZPass=1` (DBuffer decals forced a full prepass, ~600 draws a frame, for invisible decals); lock-free region-table reads in `runtime_memory_clamp` / `runtime_memory_region` (stage A no longer waits behind pool commits while new content streams in); plus D2/D2b, D3, twins, E1 + W2, L2, C3, V3, V4, M1, P1, R2/R3, L5, B1. Rejected or opt-in: dedicated stage B core, W3 (WRITE_DATA deferral), W3b (flip deferral: boot deadlock), precise frame limiter, `rhi.SyncInterval=0`; `t.MaxFPS` / the engine range do not cap in this build. |
| Motion vectors | Researched: the port's temporal upscalers are off for MediEvil (`GOW3_UPSCALER=none`), hooks are Bloodborne's. See [plan-ue4-motion-vectors.md](plan-ue4-motion-vectors.md). **Open:** map a UE4 frame. |
| FSR 3 FG | Not started. FSR-Vulkan already links a FG API with no caller. See [plan-fsr-frame-generation.md](plan-fsr-frame-generation.md). |
| DLSS SR / FG | SR bridge exists (NGX, inputs wrong for UE4). FG: NGX Vulkan (`NGX_VK_CREATE_DLSSG`), not Streamline. See [plan-dlss.md](plan-dlss.md). |
| Baseline issues | **First priority (the user, 2026-10-18).** I1 menu navigation at 4K: **fixed and verified by the user** with `GOW3_UE4_BOOT_4K=1` (boot at 4K like a PS4 Pro on a 4K TV, `ebf85f4`; opt-in, log still to collect). Any output size now boots at its size (rodata boot rect patch "Boot display size WxH"; 1440p verified by the user, T-R2). Settings split 2026-10-25: `output_resolution` (WxH / display) + `render_scale` (50-200%) replace `render_resolution` / `ue4_upscale` (migrated); the windowed size follows the output ([plan-stage-b-split.md](plan-stage-b-split.md), "Resolution split"). I2 frame pacing 50↔120 FPS: stage B (draw recording) 84-97% busy, FPS follows draws/frame, CPU-side (resolution/quality barely matter). C1 rare crash in the NVIDIA driver under a recorded draw: dumps now written on any fault. See [plan-baseline-issues.md](plan-baseline-issues.md). |
| Next | **See [plan-work-queue.md](plan-work-queue.md) (2026-10-30)**: release + upstream check, pending fixes, stage B per draw, ring reuse retest, live graphics settings, DLSS / FSR, scaling on lower-end hardware. Older list (2026-10-21): Remaining stage B: the sorted-array region table (writer cost, ~260 KB memmove per edit), `runtime_memory_gpu_protect` on the same lock, the periodic host-copy bursts (T-P1 kind B), the particle double run (`r.GPUParticle.FixDeltaSeconds=0`, untested), S3 split descriptors, present-in-order, option (c). Stability: S1 silent exits (4), a one-off pthread boot crash (T-Z4), the intro-load stall (2). Stage B's GPU memory allocations / frees during gameplay (a GPU monitor's driver lock stalls them: MSI Afterburner, plan-frame-pacing.md "CPU oscillation"). (Done: the intro movie decoding into gameplay, T-M1.) The upstream merge, then PRs. Measurement runs: diagnostics print from stage B; CPU-side tests at 50% resolution; feel tests with `run-game.ps1 -NoStats`. |

### Elsewhere (outside this knowledge base)

- The port's own technical docs (inherited, mostly Bloodborne/GoW3): `docs/upscaler.md`, `docs/motion_vectors.md`,
  `docs/parallel_gpu.md`, `docs/DEPTH_ADAPTIVE_TAA.md`, `docs/MODS.md`; Windows notes `packaging/windows/README.md`.
- Bloodborne reference: `C:\Users\Ty\MediEvil\bloodborne_pc` (`docs/CHANGES_*.md`, `docs/ROADMAP.md`).
- MGS2 reference (read only): `C:\Users\Ty\MGS2-Lab\MGSHDFix\research\docs\` (`fsr-reference.md`, `hud-dlssg.md`,
  `handoff-2026-10-01-dlss.md`, `plan-framegen-backends.md`).
