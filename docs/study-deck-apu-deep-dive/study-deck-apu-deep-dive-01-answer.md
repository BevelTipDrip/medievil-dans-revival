Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 01

## Answer

1. **Stage B is probably not running at 3.5 GHz.** This is the main new finding.
   - Data: on an OLED Deck in SteamOS's power mode (amd-pstate active, EPP `balance_performance`), a 98%-busy game
     thread sat at a **median 2.43 GHz**. David Vernet's July 2026 measurements also show that **any block longer
     than ~0.2 ms drops the core to a "sticky ~2.4 GHz plateau"** [web, LKML thread].
   - Stage B blocks several times a frame: `flip_present`, the recorder hand-offs, empty packet queues.
   - With EPP `performance` the same thread held 3.5 GHz: 1% lows +16%, p999 frame time -40%.
   - The arithmetic (section 1.2) puts stage B's 4.7x cost against the PC at either "clock 2.1x × IPC 1.3x × memory
     1.7x" (stage B at 2.4 GHz) or "clock 1.4x × IPC 1.3x × memory 2.5x" (at 3.5 GHz). **One `perf stat` of stage B's
     cycles per second decides which.** It needs no root, no build and no launch of its own.
2. **There may be a no-root route to the CPU governor.** SteamOS's `steamos-manager` user daemon exposes
   `steamosctl set-cpu-scaling-governor`, `set-cpu-boost-state`, `set-gpu-power-profile` and the TDP and GPU clock
   controls over the session D-Bus [web]. The platform study assumed EPP needs root or GameMode. Check it on 3.9.5.
3. **Microarchitecture:** the cheap code-level wins for a pointer-chasing thread on this core are:
   - fewer DRAM round trips per draw: prefetch the next packet's lookups while the current one runs;
   - hot/cold splits of the structures every draw touches;
   - `alignas(64)` on the scheduler fields that stage B, the recorder and the copy threads write (section 1.7: several
     cross-thread atomics share cache lines today [code]);
   - an SMT sibling that is idle while stage B runs. Zen 2 statically splits the reorder buffer, store queue and
     micro-op queue between busy siblings [web]. Measured here: stage B busy 79% → 70% with its sibling free [log].
     Linux **core scheduling** (`PR_SCHED_CORE`, unprivileged for our own threads) does this dynamically: no core
     taken away permanently.
4. **Huge pages, beyond the platform study:**
   - Zen 2's L1 DTLB **coalesces contiguous 4 KiB PTEs**: the kernel's Zen 2 PMU list has
     `tlb_reload_coalesced_page_hit/miss` [web].
   - Linux mTHP (16-64 KiB folios, per-size sysfs, including shmem) produces exactly that contiguity, with no 2 MiB
     alignment. A 64 KiB shmem mTHP also matches UE4's 64 KiB pool decommits, so a punch frees whole folios and splits
     nothing.
   - Zen 2 has no INVLPGB (Zen 3+): every unmap and write-revoke sends TLB-shootdown IPIs that interrupt stage B.
     `/proc/interrupts` (line `TLB`) counts them, no root.
5. **Pacing under gamescope** (from gamescope's WSI layer source, October 2026 master):
   - The layer **always gives the driver MAILBOX and does FIFO itself** over its own protocol. It forces at least 3
     images, sets `vk_xwayland_wait_ready=false` and `vk_khr_present_wait=true`, and now implements
     `VK_EXT_present_timing` with gamescope's real refresh cycle and past presentation times [web, code read].
   - So on the Deck, unlike NVIDIA on the PC, **present wait and timing report the real display**. The vblank tick can
     be phase-locked to it.
   - The OLED panel runs any integer refresh from 45 to 90 Hz [web, community], so "tick = cap = panel refresh" fits
     the Deck better than any fixed grid.
   - `VK_AMD_anti_lag`: Mesa 25.3 shipped it as an implicit layer; RADV-native in Mesa 26.3 (merged 2026-10-08) [web].
     It is the AMD counterpart of the port's Reflex path: it improves latency, not throughput.
6. **Ranked actions** are in section 5. The top three cost no build:
   - measure stage B's real clock, run-queue delay and TLB shootdowns (`perf stat`, `schedstat`, `/proc/interrupts`);
   - one launch with the governor at `performance` through `steamosctl`;
   - panel refresh = cap with VSync (FIFO) and the tick at the cap.
