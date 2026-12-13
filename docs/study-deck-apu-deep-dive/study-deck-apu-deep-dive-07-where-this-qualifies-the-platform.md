Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 07

## 6. Where this qualifies the platform study and the plan

1. **P1 (EPP `performance`)** assumed root or GameMode. `steamosctl` may do it unprivileged (2.4). The evidence is
   stronger now:
   - Vernet's data is from an **OLED** Deck in SteamOS's own mode;
   - global `performance` gave +16% 1% lows and -40% p999 without the RFC.
2. **P5 ("spinning costs boost")** and the new "> 0.2 ms block → 2.4 GHz plateau" pull in opposite directions. Both
   hold:
   - spinning on non-critical threads (stage A, recorder, DrawPrep) wastes budget;
   - short bounded spinning on the **one** critical thread can keep its clock.

   The user's report that clocks rose with the drain sleep while FPS did not (plan-linux-deck "Drain sleep") fits:
   the other cores' clocks went up, stage B's chain did not change.
3. **M1/M4 (2 MiB THP for the guest memfd)** split on every 16 KiB `mprotect` and 64 KiB punch. mTHP at 64 KiB avoids
   both, and uses Zen 2's coalescing. Try mTHP first.
4. **G1 (`vk_xwayland_wait_ready=false`)** is already set by the gamescope layer for every game it loads into
   (3.1). Only the "is the layer loaded" check remains.
5. **The 2 helpers + dedicated core run** ("stage B 79 → 70%, FPS did not follow") is the SMT effect plus a thread
   budget squeeze. Core scheduling (#7) is the variant that does not take a core from the game.
6. **The present-wait rejection** (`vk_instance.cpp:344`, "on NVIDIA the wait returned at the present itself") does
   not carry over to the Deck. Re-enable present wait on Linux under gamescope for the flip trace's display times
   before designing #10.
7. **"GPU thread user/kernel" in the stall lines is stage A**, the thread that ends submissions, not stage B. Its
   kernel share (3.4-9.6 ms per slow frame) is the yield spin's `sched_yield` system calls, consistent with the
   wait-site run (8.4k voluntary switches/s). It should not be read as stage B kernel time.
