Part of [study-deck-patch-audit](../study-deck-patch-audit.md) · section 06

## 4. Notes

- **Baseline hygiene:** the E1 baseline had `GOW3_ARENA_HOST_VISIBLE=0` (U2 off) and the E1 env keys; the deployed
  default differs in U2 (on) and in everything built since (C1, lean, C5, D4, D5, static library, #6). A first launch of
  the new build without `GOW3_ARENA_HOST_VISIBLE=0` would mix U2's bookkeeping into "the new baseline".
- **"GPU thread us/draw" in the Frame stats line is stage A's CPU time** (the GPU command thread's rusage, `amdgpu/liverpool.cpp:1980-1985`,
  `driver.cpp:662-669`), not stage B's. The drain-sleep run's lower value (7.6 vs 8.8) is stage A sleeping instead of
  yield-spinning, not cheaper draws. Use "stage B busy" and sections for stage B.
- **All Deck numbers so far carry `GOW3_FRAME_STATS=1`** (shared counters, timers on several paths). Smoothness
  judgements need a run without it (fix-inventory "Judge smoothness only from runs without the diagnostics").
- Everything with "Deck-designed" in section 1 came from earlier Deck research and is listed for completeness. Its
  tests are in the impl-* docs; this page adds only the ordering.
