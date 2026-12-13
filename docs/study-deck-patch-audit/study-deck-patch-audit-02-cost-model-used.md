Part of [study-deck-patch-audit](../study-deck-patch-audit.md) · section 02

## 0. Cost model used

From the yardstick of study-deck-rescore-rejected.md: 1 us a draw on stage B = ~1.4 ms a frame; every part of a draw
is 4-5x the PC's, memory-bound lookups 5.4-6.7x, ordered event tasks 17-26x (a timeline-semaphore ioctl per event on
RADV) [measured: plan-linux-deck.md:679-695, study-stage-b-per-draw.md section 1]. There is no idle core: stage A,
stage B and the game's main thread each use ~1 core, the recorder 63%, Wwise 58%, and four SCHED_IDLE prep workers ~19% each
with ~1.7k preemptions/s. SCHED_IDLE workers still land on stage B's SMT sibling [measured:
plan-linux-deck.md:914-919, at a capped clock]. CPU and GPU share one power budget: a pinned GPU clock held the CPU near
2 GHz, and any GPU work saved is CPU clock gained [measured: plan-linux-deck.md:904-905; inferred: platform study 8.5].
Stage B probably runs at a ~2.4 GHz plateau after short sleeps [inferred: apu deep dive 1]. The Deck has 8 logical
CPUs, so every `Available()` threshold resolves to its 8-thread value: draw pipe on (>= 8), prep workers 4 (/2),
copy threads 2 (/4), compiler threads 4 + 2 capture, recorder lean on (<= 8), pipe spin 50 us, old recorder spin
20 us [code: `renderer_vulkan/vk_rasterizer.cpp:454`, `vk_draw_prep.cpp:56`, `gpu/shim/gow3_copy.cpp:29`,
`vk_pipeline_cache.cpp:399-400`, `vk_scheduler.cpp:506`, `vk_draw_pipe.h:218`, `vk_scheduler.cpp:531`;
measured: "draw preparation workers: 4 (+1 scanner, 8 hardware threads)", every `deck-*.log`].
