Part of [study-deck-patch-audit](../study-deck-patch-audit.md) · section 01

## Short answer

- **85 distinct performance patches** found (section 1, some rows group small items): 67 on by default on the PC,
  13 designed for the Deck on `deck-lab` (9 on by default on Linux, 4 opt-in) and 5 rejected opt-ins. **Of the 67 PC
  defaults, only 2 were ever switched on the Deck**: the HZB remap, and the precise tick under Proton. About 14 more
  show a hit rate or a counter in a Deck log; the rest have no Deck data. Of the 13 Deck items, only U2 and the E1
  bundle have run.
- **(c) likely costs more than it saves on the Deck / slow hardware (5):**
  1. **Precise vblank tick, on by default** (`present_precise_tick=1`, tick 960). It spins 700 us of every ~1.1 ms
     tick: ~2/3 of a logical CPU, and on Windows at TIME_CRITICAL + MMCSS. The user's Deck ini already has it off
     (no "precise vblank tick" line in any native log). It is still the default for a fresh install, a handheld or any
     4-6 core PC.
  2. **U2 direct arena writes, default on for Linux integrated GPUs.** It measured no gain on the Deck. It adds a use-tick
     table walk to every `ObtainBuffer` on stage B (3-4 a draw). The live switch (word 2 bit 8) leaves that bookkeeping on,
     so the U2 A/B could not see its cost [code: `buffer_cache.cpp:1322-1325`, `:633-640`]. Every run since U2
     (D0-E1) had `GOW3_ARENA_HOST_VISIBLE=0`, so **the next default deploy changes the baseline** unless that key is
     kept.
  3. **Forced 16x anisotropic filtering** (`GOW3_FORCE_ANISO`, on, `6fa6819`). It is a quality item that saves
     nothing and was never measured. It adds texture bandwidth on a GPU that is 85-95% busy at 0.8-1.2 GHz and shares
     88 GB/s and ~15 W with the CPU.
  4. **The texture-set memo's 32,768-slot, ~52 MB layout** (the memo itself is essential). The 32,768 slots were a
     +1.3% PC tweak. On a 4 MB L3 / 8 MB-reach TLB, a hit costs 5.7x the PC's against 4-5x for other parts.
     Estimate 0.15-0.5 ms a frame of stage B.
  5. **Precise limiter / hold spin** (the Reflex fallback on AMD, Intel and RADV). It spins 0.7 ms per frame when capped,
     at TIME_CRITICAL on Windows. Small; zero when uncapped.
- **Most important (d), needs a measurement:**
  - the draw-prep worker count and priority. The workers feed stage B's texture memo: an unprepared draw cannot use
    the memo and binds on the ~15 us slow path. So fewer workers can cost more than the SMT relief they give;
  - the Deck-designed defaults that never ran: C1, recorder lean, C5, D4, D5, the static GPU library, #6 padding;
  - OnSubmit on stage B (E1 moved per-frame work onto the wall; its E0 split was never run);
  - lean barriers (depth sampled in place) and narrow image stages on RADV;
  - W2 / B1 targeted waits, which take a mutex per readback range inside the Deck's 17-26x events.
- **Recommended first Deck test:** the launch already planned (plan-linux-deck.md:1103-1106, the word-2 pairs 16 / 32
  / 128 / 256 / 512), with **`GOW3_ARENA_HOST_VISIBLE=0` kept in extra-env** so it matches the E1 baseline. Add the
  three word-1 screening pairs of section 3.1 in the same or the next launch. The first restart-only test after
  it: `GOW3_PREP_WORKERS=3` while watching the "unprepared draw" slow binds. Next, U2's default (the key removed), then
  `GOW3_FORCE_ANISO=0`.
