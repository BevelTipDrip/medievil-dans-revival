Part of [plan-linux-deck](../plan-linux-deck.md) · section 44

## Built and researched while the Deck was away (2026-11-04; nothing run yet)

**Built (deck-lab, not pushed):**
- Static GPU library on Linux, `98dca62` ([impl-deck-cpu-bundle.md](../impl-deck-cpu-bundle.md) G): default ON,
  `GOW3_STATIC_GPU=OFF bash build.sh` for the old shared build. PLT calls 49,039 -> 4,055, `__tls_get_addr` 5 -> 0.
  WSL `dist/` holds `MediEvil-x86_64-static.AppImage` and `-shared.AppImage` from the same commit for the A/B.
- Stage B bundle 2 ([impl-stage-b-bundle-2.md](../impl-stage-b-bundle-2.md), `50b965d`..`8dd5881`): C5 readback
  pre-check (2nd word 128), D4 Linux pool maps outside the table lock (256), D5 table lock spin + empty hook flush
  (512), #4 stage B spin before blocking (opt-in `GOW3_STAGE_B_SPIN=1`, 1024 off) with a "Stage B sleeps per frame"
  counter, #6 cache-line groups (build: `GOW3_CACHELINE_PADDING=OFF`; WSL `dist/MediEvil-x86_64-nopad.AppImage`).
- `deck.sh` gained `clocks [s] [names]` (the clock of the CPU stage B and other named threads run on, every 200 ms),
  `mem [s]` (meminfo, TTM limit, VRAM / GTT used, RSS, faults, I/O, pressure every 5 s) and
  `deploy [tree] [file]` (deploys a named `dist/` AppImage; DEPLOYED records `<commit>-<name>`).

**Studies:** [study-deck-apu-deep-dive.md](../study-deck-apu-deep-dive.md) (stage B likely at ~2.4 GHz: EPP's sticky
plateau after sleeps over ~0.2 ms; the `performance` governor via `steamosctl` may give +25-30%),
[study-deck-build-optimization.md](../study-deck-build-optimization.md) (static link, x86-64-v3 + lld, IR PGO, BOLT),
[study-native-render-paths.md](../study-native-render-paths.md) (no separate renderer; particle-sim run replay after a
per-class draw counter), [study-deck-memory-budget.md](../study-deck-memory-budget.md) (4.5-7.5 GiB free; bigger caches
gain nothing; pre-fill the guest pool for hitches; denser texture-set memo),
[study-ue4-draw-reduction.md](../study-ue4-draw-reduction.md) (UE 4.21's HZB is `2^(ceil(log2 W) - 1)`: a
two-instruction patch gives 67% the 100% pyramid, ~120-145 fewer draws; no sun cascades in the heavy view; cvars
ranked).

**Deck test order when it is back** (one change per launch; each launch needs the user's go; updated after every
build of the day, deck-lab `671a81a`):
0. Baseline trap ([study-deck-patch-audit.md](../study-deck-patch-audit.md)): every Deck run since U2 had
   `GOW3_ARENA_HOST_VISIBLE=0` in extra-env.txt; keep it in every `deck.sh env` until U2 itself is tested, or the
   baseline changes silently. Steps 1-7 below are followed by the audit's own order (its section 3): word-1 screening
   pairs, then `GOW3_PREP_WORKERS=3`, U2 at its default, `GOW3_FORCE_ANISO=0`, `GOW3_ONSUBMIT_STAGE_B=0`.
1. `deck.sh deploy` (default AppImage, `a863482`); `deck.sh checks`. Baseline in the heavy view, 67%,
   `GOW3_FRAME_STATS=1`, with `deck.sh clocks 20` (is stage B at ~2.4 GHz?) and `deck.sh mem 30`. Same launch, live:
   `deck.sh ab "0 0" "0 32"` (lean recorder), `"0 0" "0 16"` (C1), then the bundle 2 pairs C5 / D4 / D5
   ([impl-stage-b-bundle-2.md](../impl-stage-b-bundle-2.md); bits 128 / 256 / 512 off-switches).
2. Full-size HZB patch (`93d1a58`, [impl-draw-reduction.md](../impl-draw-reduction.md)): `GOW3_HZB_FULL_SIZE=1`,
   restart-only. Hidden ~63 -> ~120?, draws ~1,430 -> ~1,300? Check for pop-in. Cross-check without the patch: 81%.
3. Stage B spin #4: `GOW3_STAGE_B_SPIN=1`, live `deck.sh ab "0 1024" "0 0"`, with `deck.sh clocks`.
4. Governor `performance` via `steamosctl` (system change: the user's OK first), with `deck.sh clocks`.
5. Builds, one launch each against step 1: the v3 AppImage (`deck.sh deploy /root/src/medievil
   MediEvil-x86_64-v3.AppImage`); static vs shared and padding vs none (the `-shared` / `-nopad` images in WSL `dist/`
   are from older commits `98dca62` / `0c57f23`: rebuild them from the current commit first for a clean A/B).
6. Restart-only switches ([impl-deck-build-sched-pool.md](../impl-deck-build-sched-pool.md)), one per launch:
   `GOW3_STAGE_B_CORE_SCHED=1`, `GOW3_THREAD_NICE=1`, `GOW3_POOL_PREFILL_MB=2560`, then `GOW3_POOL_POPULATE=1` on top
   (judge the pool by hitch frames and the "Guest pool faults" line).
7. Then: `GOW3_UE4_CVARS` items 4-5 of the UE4 study one per launch, `RADV_FORCE_VRS=2x2` at 100%, the render-scale
   curve 67 / 80 / 100; the particle-sim skip after the N0 line gives its shader hashes (impl-draw-reduction.md).
