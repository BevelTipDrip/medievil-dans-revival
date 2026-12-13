Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 06

## 5. Ranked actions

Impact is on stage B (us a draw) or the heavy-view frame, all [inferred] unless marked. "Launch" means a run with the
user's go, one change.

| # | Action | Kind | Expected impact | Test | Root |
|---|---|---|---|---|---|
| 1 | **Measure stage B's real clock, misses, TLB, run delay, shootdowns** (4.2) | measurement, rides on any planned launch | decides 2-9. If stage B runs ~2.4 GHz, clock is the first lever; if ~3.5, memory layout is | `perf stat` + `schedstat` + `/proc/interrupts`, 10 s each in the heavy view | no |
| 2 | **Governor `performance` via `steamosctl set-cpu-scaling-governor performance`** (or the sysfs EPP as root) | setting | if row 1 of 1.2 holds: stage B up to ~25-30% faster per draw (2.4 → 3.5 GHz on the clock-bound part); FPS +5-20% until the GPU or the power budget limits; lows better (Vernet: +16% 1% lows) | 1 launch, same spot; log FPS, lows, stage B us/draw, **GPU clock** (the trade) and socket power | no if steamosctl works |
| 3 | **Panel refresh = cap = tick, VSync on (gamescope FIFO), precise tick off** | settings (QAM + launcher) | pacing: removes the 11.1 / 22.2 ms alternation at 90 Hz; not FPS | 2 launches: 60 Hz / cap 60 vs 90 Hz / no cap; flip trace + the user's overlay | no |
| 4 | **Stage B: no block > 0.2 ms when the wait is short** (bounded spin before sleeping, stage B only) | code S, toggle | keeps stage B off the 2.4 GHz plateau under the default EPP; 0-15% of stage B; small if #2 already ships | toggle A/B in one launch, with the governor at default; count stage B sleeps > 0.2 ms | no |
| 5 | **Next-packet prefetch + batched lookups in stage B** (1.5) | code S-M, toggle | 0.3-1 us a draw if the lookups miss (decided by #1's DRAM fills per draw) | toggle A/B; `ls_sw_pf_dc_fill.*` vs `ls_inef_sw_pref.*` | no |
| 6 | **`alignas(64)` per-writer groups in `Scheduler`; per-thread `Gow3Stats`** (1.7) | code S | 0.05-0.2 us a draw; cleaner measurements | A-B-A builds | no |
| 7 | **Core scheduling cookie on stage B** (1.3) | code S, toggle | stage B -5-10% per draw; FPS -5% to +5% | toggle A/B; run delay of the game's threads | no (needs `CONFIG_SCHED_CORE`) |
| 8 | **rtkit nice -10 on stage B and the vblank thread; `PR_SET_TIMERSLACK` 1 ns on the vblank thread** | code S | run-queue delay off the chain (decided by #1's `schedstat`); lows | toggle; `schedstat` run delay before/after | no (rtkit) |
| 9 | **mTHP: anon 32/64 KiB `always`, shmem 64 KiB `always` (or `advise` + `MADV_HUGEPAGE` on the guest views)** | sysfs, then code | DTLB coalescing; 0-5% of stage B and the game's threads; only if #1 shows 4 KiB L2-TLB misses | 1 launch per setting, coalesced-hit counter | yes (sysfs) |
| 10 | **Present timing / present wait as the tick's phase source** (3.4 items 2-3) | code M | steadier frame starts at tick = refresh; fewer one-refresh misses | flip trace with display times (works under gamescope) | no |
| 11 | **GPU power profile read; `UNCAPPED` once if it reads `CAPPED`** | setting | GPU leg; may cost CPU clock | 1 launch; GPU and CPU clocks both | no (steamosctl) |
| 12 | **`VK_AMD_anti_lag`** (layer in 26.1, native in 26.3) behind the limiter switch | code S-M | latency (the ~15 ms GPU queue), not FPS | flip trace submit → presented | no |
| 13 | Steam limiter with `GAMESCOPE_WSI_FRAME_LIMITER_AWARE=1` (needs a `run.py` prefix) | setting | driver-paced cap; compare lows | 1 launch | no |
| 14 | Dedicated core + `pm_qos_resume_latency_us=0` on its CPU | sysfs, measurement only | shows whether C-state exit causes the 2.4 GHz plateau | 1 launch | yes |
| 15 | Not recommended: per-core min CCLK (`pp_od_clk_voltage`), `min_perf` floors, a pinned GPU clock, uclamp, SCHED_RR on stage B | — | measured or reported regressions | — | — |

Order: 1 on the next planned launch. 2 and 3 are one launch each. Then 4-8 as toggles: each is a bit in
`GOW3_TOGGLE_FILE`, so one launch carries several A/Bs. 9 and 14 are root measurements, reverting at reboot.
