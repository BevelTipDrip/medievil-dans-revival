# Plan: Linux build, Steam Deck first, shared-memory fixes, remote dev loop

Status: research only, 2026-11-03. Nothing was built, launched or committed. Parent: [START-HERE.md](START-HERE.md),
work queue items 9 and 10 ([plan-work-queue.md](plan-work-queue.md)). Related: [study-guest-memory-direct.md](study-guest-memory-direct.md),
[study-frame-cost-2026-10-29.md](study-frame-cost-2026-10-29.md), [fix-inventory.md](fix-inventory.md),
[gpu-threading-reference.md](gpu-threading-reference.md). Bloodborne reference: `bloodborne_pc` at `3c57da4` (0.51).

Marks: **[code]** read in this repo's code or scripts at `lab` `8db8193`. **[report]** from an upstream issue or PR
(other people's hardware; not the user's). **[web]** from a web source (Sources at the end). **[inferred]** reasoning,
not checked. "Verified" in the project's sense (the user confirmed it in game) applies to nothing on this page yet.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Answer](plan-linux-deck/plan-linux-deck-01-answer.md) · 2026-11-03
- 02 · [1. Current state of Linux](plan-linux-deck/plan-linux-deck-02-current-state-of-linux.md) · 2026-11-03
- 03 · [2. Hardware facts that shape the plan](plan-linux-deck/plan-linux-deck-03-hardware-facts-that-shape.md) · 2026-11-03
- 04 · [3. Build environment](plan-linux-deck/plan-linux-deck-04-build-environment.md) · 2026-11-03
- 05 · [4. Quick baseline: the Windows build under Proton](plan-linux-deck/plan-linux-deck-05-quick-baseline-the-windows-build.md) · 2026-11-03
- 06 · [5. Shared-memory (UMA) and handheld fixes](plan-linux-deck/plan-linux-deck-06-shared-memory.md) · 2026-11-03
- 07 · [6. Remote dev loop for the Deck](plan-linux-deck/plan-linux-deck-07-remote-dev-loop.md) · 2026-11-03
- 08 · [7. Proposed order, with tests](plan-linux-deck/plan-linux-deck-08-proposed-order-with-tests.md) · 2026-11-03
- 09 · [8. Open questions](plan-linux-deck/plan-linux-deck-09-open-questions.md) · 2026-11-03
- 10 · [Sources](plan-linux-deck/plan-linux-deck-10-sources.md) · 2026-11-03
- 11 · [Decisions and answers (the user, 2026-11-03)](plan-linux-deck/plan-linux-deck-11-decisions-and-answers.md) · 2026-11-03
- 12 · [The Deck as found (2026-11-03, read over SSH)](plan-linux-deck/plan-linux-deck-12-the-deck-as-found.md) · 2026-11-03
- 13 · [The user's direction on performance (2026-11-03)](plan-linux-deck/plan-linux-deck-13-the-users-direction-on-performance.md) · 2026-11-03
- 14 · [Proton run 1 (2026-11-03, v2.0.0 package, SteamOS 3.6.20 before the update; log `data/deck-proton-1.log`)](plan-linux-deck/plan-linux-deck-14-proton-run-1.md) · 2026-11-03
- 15 · [Proton run 2 (2026-11-03, after the update; v2.0.0 package; log `data/deck-proton-2.log`)](plan-linux-deck/plan-linux-deck-15-proton-run-2.md) · 2026-11-03
- 16 · [Proton runs 3-4 (2026-11-03, settings changed by the user while exploring)](plan-linux-deck/plan-linux-deck-16-proton-runs-3-4.md) · 2026-11-03
- 17 · [Branch `deck-lab` (2026-11-03, the user)](plan-linux-deck/plan-linux-deck-17-branch-deck-lab.md) · 2026-11-03
- 18 · [Native run 1 (2026-11-03, AppImage of `8072f54`, `GOW3_FRAME_STATS=1`; log `data/deck-native-1.log`, partial)](plan-linux-deck/plan-linux-deck-18-native-run-1.md) · 2026-11-03
- 19 · [Native run 2 (2026-11-03, same AppImage; log `data/deck-native-2.log`)](plan-linux-deck/plan-linux-deck-19-native-run-2.md) · 2026-11-03
- 20 · [Native run 3: stage B by part (2026-11-03, AppImage of `56e323b`; `GOW3_FRAME_STATS=1 GOW3_SECTIONS=1 GOW3_SLOW_FRAMES=1.4`; log `data/deck-native-3.log`)](plan-linux-deck/plan-linux-deck-20-native-run-3-stage-b.md) · 2026-11-03
- 21 · [Native run 4: flip trace (2026-11-03, `GOW3_FRAME_STATS=1 GOW3_FLIP_TRACE`; log `data/deck-native-4.log`, trace `research-data/flip/deck-native-4.csv`)](plan-linux-deck/plan-linux-deck-21-native-run-4-flip-trace.md) · 2026-11-03
- 22 · [Native run 5: render scale 67% (2026-11-03; log `data/deck-native-5.log`, trace `research-data/flip/deck-native-5.csv`)](plan-linux-deck/plan-linux-deck-22-native-run-5-render-scale.md) · 2026-11-03
- 23 · [Test settings by file (2026-11-03, the user's request; `a15b5cb`)](plan-linux-deck/plan-linux-deck-23-test-settings-by-file.md) · 2026-11-03
- 24 · [Native run 6: `GOW3_UFFD=1` (2026-11-03, AppImage `a15b5cb`, settings by extra-env.txt; log `data/deck-native-6.log`, trace `research-data/flip/deck-native-6.csv`)](plan-linux-deck/plan-linux-deck-24-native-run-6-gow3_uffd1.md) · 2026-11-03
- 25 · [Direction (the user, 2026-11-03): build for the Deck's architecture, not around the PC's](plan-linux-deck/plan-linux-deck-25-direction.md) · 2026-11-03
- 26 · [U5 gate 1: probes on the Deck (2026-11-03, SteamOS 3.9.5, RADV 26.1.99; built from `bloodborne_pc/tools`, run over SSH, not the game)](plan-linux-deck/plan-linux-deck-26-u5-gate-1-probes.md) · 2026-11-03
- 27 · [Native run 7: gate 2 stats (2026-11-03, AppImage `3efee7a`, `GOW3_FRAME_STATS=1` by file; log `data/deck-native-7-crash.log`)](plan-linux-deck/plan-linux-deck-27-native-run-7-gate-2.md) · 2026-11-07
- 28 · [Native run 8: gate 2 in the graveyard (2026-11-03, AppImage `aec1592`, 67%; log `data/deck-native-8.log`)](plan-linux-deck/plan-linux-deck-28-native-run-8-gate-2.md) · 2026-11-03
- 29 · [Native run 9: fence lag (2026-11-03, AppImage `579c9d2`, 67%; log `data/deck-native-9.log`)](plan-linux-deck/plan-linux-deck-29-native-run-9-fence-lag.md) · 2026-11-03
- 30 · [Gate 2 A/B attempt (2026-11-03, `f97479f`, reverted in `ba95907`)](plan-linux-deck/plan-linux-deck-30-gate-2-a-b-attempt.md) · 2026-11-03
- 31 · [U5-2 implemented (2026-11-03, `0771a23`; not run yet)](plan-linux-deck/plan-linux-deck-31-u5-2-implemented.md) · 2026-11-04
- 32 · [U5-2 A/B on the Deck (2026-11-04, AppImage `0771a23`, 67%, GPU clock auto; logs `data/deck-u5-2-{A,B0,B2}.log`)](plan-linux-deck/plan-linux-deck-32-u5-2-a-b.md) · 2026-11-04
- 33 · [Pinned GPU clock (2026-11-04, the user; log `data/deck-u5-2-B2-1600.log`, partial)](plan-linux-deck/plan-linux-deck-33-pinned-gpu-clock.md) · 2026-11-04
- 34 · [Wait sites and per-thread CPU (2026-11-04, AppImage `0771a23`, fences off, auto clocks except the last ~30 s; log `data/deck-waitsites-1.log`)](plan-linux-deck/plan-linux-deck-34-wait-sites-and-per-thread.md) · 2026-11-04
- 35 · [Drain sleep (2026-11-04, AppImage `ea8f4c1`, fences off, auto clocks; log `data/deck-drain-sleep-1.log`)](plan-linux-deck/plan-linux-deck-35-drain-sleep.md) · 2026-11-04
- 36 · [What the per-frame EOP wait is (2026-11-04, study-eop-wait-site.md, static, 01.02)](plan-linux-deck/plan-linux-deck-36-what-the-per-frame-eop.md) · 2026-11-04
- 37 · [U2 implemented (2026-11-04; not run yet)](plan-linux-deck/plan-linux-deck-37-u2-implemented.md) · 2026-11-04
- 38 · [U2 A/B, early frame EOP, and the submission gates (2026-11-04)](plan-linux-deck/plan-linux-deck-38-u2-a-b-early-frame.md) · 2026-11-04
- 39 · [Decode pacing D0-D2 (2026-11-04, AppImage `fb62432`, 67%, auto clocks, helpers Auto, no dedicated core; logs `data/deck-decode-D{0,1,2}.log`)](plan-linux-deck/plan-linux-deck-39-decode-pacing-d0-d2.md) · 2026-11-04
- 40 · [HZB resolution and culling (2026-11-04; runs 4 and 5, same spot and settings but render scale)](plan-linux-deck/plan-linux-deck-40-hzb-resolution-and-culling.md) · 2026-11-04
- 41 · [E1 and the fix hit rates (2026-11-04)](plan-linux-deck/plan-linux-deck-41-e1-and-the-fix-hit.md) · 2026-11-04
- 42 · [Stage B per draw (2026-11-04, study-stage-b-per-draw.md; C1 built in `f03ee52`, not run)](plan-linux-deck/plan-linux-deck-42-stage-b-per-draw.md) · 2026-11-04
- 43 · [Deck test tooling (2026-11-04): `research/tools/deck.sh` + `deck_summary.py`](plan-linux-deck/plan-linux-deck-43-deck-test-tooling.md) · 2026-11-04
- 44 · [Built and researched while the Deck was away (2026-11-04; nothing run yet)](plan-linux-deck/plan-linux-deck-44-built-and-researched-while.md) · 2026-11-04
- 45 · [Baseline 1 and live A/Bs (2026-11-04, AppImage `a863482`, 67%, helpers Auto, no dedicated core, auto clocks, Mailbox; log `data/deck-baseline-1-ab.log`)](plan-linux-deck/plan-linux-deck-45-baseline-1-and-live.md) · 2026-11-04
- 46 · [Finer occlusion culling on the Deck (2026-11-04, AppImage `a4250a2`, baseline settings + `GOW3_HZB_FULL_SIZE=1`, Mailbox; log `data/deck-hzb-1.log`)](plan-linux-deck/plan-linux-deck-46-finer-occlusion-culling.md) · 2026-11-04
- 47 · [Decisions after the culling run (the user, 2026-11-04)](plan-linux-deck/plan-linux-deck-47-decisions-after-the-culling-run.md) · 2026-11-04
- 48 · [Spin, compact texture memo and the task split (2026-11-04)](plan-linux-deck/plan-linux-deck-48-spin-compact-texture-memo.md) · 2026-11-05
- 49 · [CPU clocks and the power cap (2026-11-04/05; log `data/deck-epp-perf-1.log`, `data/deck-dedicated-1.log`)](plan-linux-deck/plan-linux-deck-49-cpu-clocks-and-the-power.md) · 2026-11-05
- 50 · [Cutting CPU work: stage A's wait and the game thread's top samples (2026-11-05, built, not run; impl-cpu-waste.md)](plan-linux-deck/plan-linux-deck-50-cutting-cpu-work-stage.md) · 2026-11-05
- 51 · [Stage A hybrid drain wait (2026-11-05, AppImage `d6029de`, `GOW3_DRAIN_HYBRID=1`, frame stats without sections; log `data/deck-drain-hybrid-1.log`)](plan-linux-deck/plan-linux-deck-51-stage-a-hybrid-drain-wait.md) · 2026-11-05
- 52 · [Stage B per draw, round 2 (2026-11-05, branch `stage-b-per-draw-2`; impl-stage-b-per-draw-2.md; not run)](plan-linux-deck/plan-linux-deck-52-stage-b-per-draw-round.md) · 2026-11-05
- 53 · [Per-draw cuts R1 / R2 / T1 / T2 on the Deck (2026-11-05, AppImage `c71e87c`, drain hybrid on, `GOW3_TEXSET_WIDE=1 GOW3_REGION_INDEX=1`, frame stats without sections; log `data/deck-perdraw-1.log`)](plan-linux-deck/plan-linux-deck-53-per-draw-cuts-r1-r2.md) · 2026-11-05
- 54 · [A flat 60 on the Deck (the user, 2026-11-05)](plan-linux-deck/plan-linux-deck-54-a-flat-60.md) · 2026-11-05
- 55 · [Deck Optimized preset (2026-11-05, launcher; built, not run)](plan-linux-deck/plan-linux-deck-55-deck-optimized-preset.md) · 2026-11-06
- 56 · [Single GPU particle pass, live (2026-11-05, `d20f010`; built, not run)](plan-linux-deck/plan-linux-deck-56-single-gpu-particle-pass-live.md) · 2026-11-05
- 57 · [Stage A per packet: A1 / A2 / A3 (2026-11-05, built, not run; impl-stage-a-decode.md)](plan-linux-deck/plan-linux-deck-57-stage-a-per-packet-a1.md) · 2026-11-07
- 58 · [Clock push-pull at GPU auto (2026-11-06; the user's model; tooling `5ead842`, not run)](plan-linux-deck/plan-linux-deck-58-clock-push-pull-at-gpu.md) · 2026-11-06
- 59 · [CPU cuts at a 60 cap (2026-11-06; tooling `7379aa0`, signal waits `2a6efea`; not run)](plan-linux-deck/plan-linux-deck-59-cpu-cuts-at-a-60.md) · 2026-11-07
- 60 · [Hilltop Mausoleum lighting: pool pages leaked on Linux (2026-11-06/07; fixed `7246f88` + `f74e1a1`)](plan-linux-deck/plan-linux-deck-60-hilltop-mausoleum-lighting-pool-pages.md) · 2026-11-07
- 61 · [Cuts redo with draw preparation alive (2026-11-07, build `4f49400-a3restart`: A3 restart-only)](plan-linux-deck/plan-linux-deck-61-cuts-redo-with-draw-preparation.md) · 2026-11-08
- 62 · [Cemetery Hill heavier than before (2026-11-08, the user; build `e3112f4`)](plan-linux-deck/plan-linux-deck-62-cemetery-hill-heavier-than-before.md) · 2026-11-08
- 63 · [Deck freezes after quitting (the user, "every few runs"; capture 2026-11-08 ~18:15, `data/deck-quit-freeze-20261108.txt`)](plan-linux-deck/plan-linux-deck-63-deck-freezes-after-quitting.md) · 2026-11-08
