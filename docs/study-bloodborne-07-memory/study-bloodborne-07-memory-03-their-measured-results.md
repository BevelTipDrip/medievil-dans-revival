Part of [study-bloodborne-07-memory](../study-bloodborne-07-memory.md) · section 03

## 2. Their measured results

| Where | Result | Kind | Ref |
|---|---|---|---|
| **Deck**, standing in the world (2026-10-23) | `0 write faults/s`, `0 mirrors of 0 MiB`, `host copies 0/frame`, `write traps hit 0` (no FPS given) | doc-m | `docs/unified_memory.md:17-19` |
| **Deck**, standing (FSR 4.1.1) | 68.6 → 72 FPS: draw-preparation workers off below 12 threads, CLEAR_STATE only touched blocks, fetch-shader decode cache, texture sets reused. GPU clock 1345 → 1400 MHz (15 W shared budget); stage A 15.3 → 13.9 us a draw | doc-m | `CHANGES_0.7.md:64-66`; `NIGHT_2026-10-25.ru.md:9-10`, `:25-30` |
| **Deck** | 63.5 → 65 FPS: stage A no longer waits for the GPU before descriptor tables when the frame's tasks only read CPU data. GPU waits ~70 → 1-3 ms/s | doc-m | `CHANGES_0.7.md:67-68`; `SESSION_2026-10-24_25.ru.md:26-29` |
| **Deck** | FSR 1 59 → 65 FPS (PGO + constant sync); FSR 4.1.1 48.8 → 51.3 (PGO); FG 34.9 → 38.4 | doc-m | `SESSION_2026-10-24_25.ru.md:10-11`; `CHANGES_0.7.md:63`, `:71` |
| **Deck** limit | GPU 97% busy and the 15 W limit; stage B 10-15 us a draw vs 2.7 on the PC (L3 size) | doc-m | `NIGHT_2026-10-25.ru.md:53-56` |
| **Deck** regression | lazy imports: GTT 8.1 GiB, device lost after ~80 min → fixed (lazy off) | doc-m | `CHANGES_0.7.md:142`; `bbport_guest_memory_lazy.cpp:205-210` |
| **Deck** regression | heap shrink: black blotches, missing reflection (139 of 143 freed ranges deleted late) → fixed | doc-m | `NIGHT_2026-10-25.ru.md:31-35` |
| **Deck** | 4 KiB memfd pages cost the GPU 0.8 ms a frame (TLB) → `MADV_HUGEPAGE` | doc-c | `backing.c:11-13` |
| PC, RX 7800 XT | GPU-written labels: ~330 a frame (61k/s) moved to the GPU; same FPS (233; 4 cores ~217 vs ~215) | doc-m | `CHANGES_after_0.4.md:9-21` |
| PC | submission overlap K=2: 101 → 154 FPS (Yahar'gul 1080p); K 2-6 no change in another scene; flush interval 500-1000 us +0.5% (noise), 4000-8000 worse | doc-m | `gnm_driver.cpp:9-12`; `CHANGES_after_0.5.md:201-205` |
| PC | layer module vs sparse arena 234 vs 213 FPS | doc-m | `CHANGES_0.6.md:18-19` |
| PC | occlusion queries counted only while open: 164 → 189 FPS (~0.8 ms GPU a frame) | doc-m | `CHANGES_0.7.md:57-61` |
| PC (dGPU only) | frame-sized GPU write left in system memory 95 → 132 FPS; FPS −28% after 17 min of teleports (mirror marks never cleared) → fixed | doc-m | `CHANGES_after_0.5.md:337-355`, `:418-446` |
| Regression (dGPU) | vertex explosions where a buffer crossed the boundary between two pieces of a grown heap | doc-c | `CHANGES_0.7.md` Fixes |
| Regression | flicker: a constant-RAM dump while the reading draw was still queued (~1 of 1000 dumps) → GPU wait over in-place reads | doc-m | `raster_pipe.cpp:263-267` |
| Regression | a label the guest waited for forever (pin race) → mutex | doc-c | `runtime_memory.c:158-162` |
| Open | #32 heap corruption, rare, AMD incl. Deck | doc-c | `GitHub_review_2026-10-26.ru.md:89` |

Their Deck FPS changes come from CPU work and from narrowing one memory wait. **Their docs have no Deck A/B of the
memory model itself**, and none of GPU-ordered fences against CPU fences: the Deck has run GPU labels since 0.4/0.5.
