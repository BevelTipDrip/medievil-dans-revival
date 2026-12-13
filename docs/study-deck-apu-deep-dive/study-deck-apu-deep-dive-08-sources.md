Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 08

## Sources

Hardware and microarchitecture:
- Chips and Cheese, "Van Gogh, AMD's Steam Deck APU" (2023-03-05): https://old.chipsandcheese.com/2023/03/05/van-gogh-amds-steam-deck-apu/
- 7-cpu, AMD Zen 2 (caches, TLBs, 2 page walkers, PDC 64, mispredict 18, ROB/LQ/SQ, 22 misses): https://7-cpu.com/cpu/Zen2.html
- Linux perf Zen 2 event list (coalesced-page DTLB events, table walker, L2 latency, software prefetch fills):
  https://github.com/torvalds/linux/tree/master/tools/perf/pmu-events/arch/x86/amdzen2
- SMT static partitioning (Mike Clark, AMD): Chips and Cheese interview (2024-07-15) https://chipsandcheese.com/2024/07/15/a-video-interview-with-mike-clark-chief-architect-of-zen-at-amd/ ;
  Hot Chips 28 slides https://old.hotchips.org/wp-content/uploads/hc_archives/hc28/HC28.23-Tuesday-Epub/HC28.23.90-High-Perform-Epub/HC28.23.930-X86-core-MikeClark-AMD-final_v2-28.pdf ;
  AnandTech Zen SMT https://at-web1.www.anandtech.com/show/10591/amd-zen-microarchiture-part-2-extracting-instructionlevel-parallelism/6
- PTE coalescing on Zen (academic, MEMSYS 2023; text not extracted here): https://www.memsys.io/wp-content/uploads/2023/09/19.pdf
- OLED LPDDR5-6400, 102.4 GB/s: https://www.pcgamer.com/steam-deck-memory-channels-lpdd5 ,
  https://adminnet.anandtech.com/print/21133/valves-steam-deck-oled-bigger-display-new-soc-faster-memory-more-storage-same-performance
- INVLPGB broadcast TLB invalidation, Zen 3+, Linux 6.15: https://www.phoronix.com/news/AMD-INVLPGB-Ready-For-Linux

Power and clocks:
- Vernet, "[RFC PATCH 0/4] cpufreq/amd-pstate: Per-core EPP boost for recently-busy CPUs" (2026-07-28): https://lkml.iu.edu/2607.3/07278.html ;
  reply with OLED correction, 0.2 ms plateau, uclamp discussion (2026-07-30): https://lkml.iu.edu/2607.3/12399.html ;
  doc patch: https://lkml.iu.edu/2607.3/07287.html ; LWN: https://lwn.net/Articles/1085871/
- Van Gogh per-core CCLK via `pp_od_clk_voltage`: https://mirror.iscas.ac.cn/git/github.com/kvm-riscv/linux/-/commit/0d90d0ddd10e576dbbad64486c263e5e86bbcdd7 ,
  https://lab.nexedi.cn/kirr/linux/-/commit/3dc8077fb00ba769b18d115b08935df388d33d2b
- Van Gogh CAPPED / UNCAPPED power profiles (Linux 6.4): https://lab.node.vifib.com/kirr/linux/-/commit/31865e96f9eb52ced6d5e23f9f3a5376f81c9410.patch ,
  https://www.phoronix.com/news/AMDGPU-Linux-6.4-Steam-Deck-PWR
- steamos-manager (README, interfaces): https://github.com/hhd-dev/steamos-manager-hhd (mirror; upstream gitlab.steamos.cloud/holo/steamos-manager);
  `steamosctl` commands (third-party man page): https://linuxcommandlibrary.com/man/steamosctl
- amd-pstate admin guide: https://docs.kernel.org/admin-guide/pm/amd-pstate.html

Pacing:
- gamescope WSI layer source (MAILBOX to the driver, min 3 images, `vk_khr_present_wait`, present timing, limiter protocol):
  https://github.com/ValveSoftware/gamescope/blob/master/layer/VkLayer_FROG_gamescope_wsi.cpp (read 2026-11-04)
- RADV-native `VK_AMD_anti_lag` (Mesa 26.3, merged 2026-10-08): https://mixed-news.com/en/?p=36345 ,
  https://phoronix.com/news/Mesa-26.3-RADV-VK_AMD_anti_lag ; Mesa 25.3 layer: https://www.phoronix.com/news/Mesa-Vulkan-AMD-Anti-Lag
- OLED refresh 45-90 Hz and the unified limiter slider (community): https://steamcommunity.com/app/1675200/discussions/0/4513255384646158768 ,
  https://lemm.ee/post/16871769

Linux:
- Core scheduling (`PR_SCHED_CORE`): https://docs.kernel.org/admin-guide/hw-vuln/core-scheduling.html
- Transparent huge pages incl. mTHP and shmem per size, `MADV_COLLAPSE`, `PR_THP_DISABLE_EXCEPT_ADVISED`: https://docs.kernel.org/admin-guide/mm/transhuge.html
- SteamOS 3.8.10 (Linux 6.16, LAVD support): https://phoronix.com/news/SteamOS-3.8.10-Stable ; scx_lavd: https://lwn.net/Articles/991205/

Repo: `gpu/shadps4/video_core/renderer_vulkan/vk_draw_pipe.h:167-277`, `vk_scheduler.h:1060-1191`,
`vk_swapchain.cpp:307-337`, `vk_instance.cpp:344-366`; `gpu/shadps4/core/libraries/videoout/driver.cpp:104-130`,
`:1022`, `:1180-1240`, `:1314-1412`; `gpu/shadps4/common/thread.cpp:40-80`; `gpu/shim/gow3_threads.h:95-140`;
`gpu/shim/gow3_toggles.h:116-279`; `gpu/shadps4/video_core/amdgpu/liverpool.cpp:1977-1990`;
`research/docs/data/deck-native-8.log` (stall lines ~1100-1115).
