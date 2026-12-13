Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 04

## Run 2 (2026-10-18 ~02:22-02:26, the user): crash while loading into a level

- Build: PDB lab build of `783b25a` (`out/medievil-runtime.exe` + `.pdb`, installed 02:20; same code as run 1).
- Settings changed from run 1: `render_resolution=native` **and** `ue4_quality=console` (two changes; log line 2).
  Ran at ~160 FPS (stage B 67% busy) until the crash. Log: [data/run2-crash-2026-10-18.log](../data/run2-crash-2026-10-18.log).
- Crash report (the runtime's own, `src/probe.c:120`):
  `Fault: read access to 0000000000000130 at nvoglv64.dll+0xe19d80 (thread 19980)`, thread `gow3:VkRecorder`, `rcx=0 rdx=0`.
- Symbolized with the PDB (`cdb -z`): `nvoglv64.dll` ← `Vulkan::Rasterizer::DrawRecord::<lambda2>+0x82`
  (`vk_rasterizer.cpp:1122-1137`, the recorded draw) ← `RecordChunk::Execute` (`vk_scheduler.cpp:308`, inlined) ←
  `Scheduler::RecorderThread+0x412`. The return address follows the `vkCmdDrawIndexed` call (dispatch slot 0x3f8,
  indexed branch); the preceding `vkCmdBindPipeline` returned.
- Reading: the driver dereferenced a null object while executing an indexed draw. NVIDIA resolves bound state at draw
  time, so the null can be the bound pipeline or other state the draw uses (index / vertex buffer, descriptors).
  A null pipeline handle is unlikely: `GraphicsPipeline` asserts on creation failure (`vk_graphics_pipeline.cpp:436`)
  and the async compiler returns `nullptr` (draw skipped) while a pipeline is pending (`vk_pipeline_cache.cpp:715-760`).
  **Not resolved by reading.** Same thread whose chunk handoff upstream 1.3.2 fixed (`783b25a`, null-chunk race).
- Next (C1): reproduce with `research/tools/run-game.ps1 -Validation -Tag c1-validation` (Khronos layer installed
  2026-10-18, names the null handle), WinDbg attached (`windbg.ps1`) for the full state at `fatal_exception`.
  Is it reproducible at the same place? (ask the user)
- The user did not reach gameplay in run 2, so the menu test (T-I1a) is still open.
- Suspects (the user's guess, 2026-10-18: the launcher's "GPU data" settings, all default in run 2):
  "Two-stage GPU pipeline" Auto = on at 16 threads (`GOW3_DRAW_PIPE`, launcher app setting, not in the ini) is the
  prime one: the crashing draw was prepared on stage B and replayed on the recorder thread. "Deferred GPU readbacks"
  on (`deferred_readback=1`) and "GPU readbacks" Relaxed (`GOW3_READBACKS`) change copy-back timing, less direct.
  "Game reads GPU data without waiting" off (`stale_readback=0`): unlikely.
- Order: C1a `run-game.ps1 -Validation -Tag c1-validation` (same area); if no crash, C1b same without validation
  (validation timing can hide a race); C1c `-Env @{GOW3_DRAW_PIPE='0'} -Tag c1-drawpipe-off`; readback settings
  only after that.
