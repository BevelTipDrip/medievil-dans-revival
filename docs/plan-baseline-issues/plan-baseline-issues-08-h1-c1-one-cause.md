Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 08

## H1 + C1: one cause? (2026-10-18)

**Repro scenario (the user):** load into the Graveyard level and leave the game idle. Freeze (H1) after ~2 min in
run i2-profile-4k; crash (C1) after ~4 min in run i2-profile-4k-2. Run 2's crash was at a cutscene / level load.

Hypothesis H-race: stage A submits (readback → `Finish` → `SubmitExecution`) **while stage B is still recording**.
- H1 showed exactly that state: stage B recorded host copies into the chunk after stage A's kick.
- C1 fits the same race: if stage A hands over and submits stage B's chunk in the middle of a draw, the draw's first
  commands (index / vertex buffer binds, from `EmitVertexBuffers` / `EmitIndexBuffer`, `vk_rasterizer.cpp:1004-1007`)
  end in one command buffer, and `bindPipeline` + `drawIndexed` (the `DrawRecord` lambda, `:1122-1137`) in the next,
  where no index buffer is bound: the driver reads a null object at `vkCmdDrawIndexed` (both crashes), after a
  `vkCmdBindPipeline` that returned.
- So one race, two outcomes: pending host copies → H1 freeze; split draw → C1 crash. Run 2's crash predates fix L4, so
  the race is upstream's; L4 only stops it from freezing (and may turn some freezes into crashes).
- Not shown yet: how stage B records while stage A runs a command callback (`ProcessCommands` drains first,
  `liverpool.cpp:91`).

Test T-race: the Graveyard idle scenario with the two-stage pipeline off (`GOW3_DRAW_PIPE=0`), ~10 minutes. Neither
freeze nor crash → H-race very likely; then find the path where stage B records during stage A's submit. A crash or
freeze anyway → the race is elsewhere (recorder vs. presenter?), next is the validation layer.

### T-race result (2026-10-18 04:01-04:10, launched by Claude with the user's go)

`GOW3_DRAW_PIPE=0` + 4K boot, build `5247265`, Graveyard idle (the user). Log
[data/t-race-drawpipe-off.log](../data/t-race-drawpipe-off.log): no `Draw pipe:` lines (pipeline really off), **no fault,
no freeze in ~9 minutes**, clean exit (code 0); FPS per 5 s window min 55.7 / median 85.1 / max 239.7 (106 windows).
The two runs with the pipeline on failed at ~2 min (H1) and ~4 min (C1) in the same scenario. One run: moderate
evidence for H-race, not proof. Next: find the path where stage B records during stage A's submit.

### Root cause found (2026-10-18, read-only trace + checked by hand)

**`Liverpool::ProcessCommands` drained stage B only when its first `num_commands` check saw a command**
(`liverpool.cpp:89-104` before the fix). `num_commands` is atomic and `SendCommand` (liverpool.h:134-152) adds to it
from any thread; `ProcessCommands` runs once per PM4 packet (liverpool.cpp:141, 406, 737, 1370) while stage B is busy.
A command queued by a guest thread between the check and the loop ran on stage A **beside stage B**: readbacks
(`BufferCache::ReadMemory` → `DownloadMemory`: `CopyBuffer` record + `Finish()`, buffer_cache.cpp:179-213),
`TextureCache::ResolveReadbacks` (`Wait`/`Flush`), non-EOP flips (`PrepareFrame` on `draw_scheduler`). On Windows a
guest thread's fault posts these with `assume_locks=false` (page_manager.cpp:69-84), and `Rasterizer::ReadMemory`'s
own drain does nothing off stage A (vk_rasterizer.cpp:412), so `ProcessCommands` was the only drain.
- H1: stage A in `SubmitExecution` kicks (owner = A); stage B keeps drawing, `RecordHostCopy`s (non-atomic
  `++host_copies_issued` on two threads, vk_scheduler.h:837-843), ends each draw with a non-forced `KickRecording()`
  (owner = B, chunk < 32 KiB stays), runs out of packets and sleeps → stage A waits forever. Matches the snapshot.
- C1 (inferred, consistent): stage A's `SubmitExecution` ends rendering, submits, allocates a new command buffer and
  invalidates dynamic state while stage B is between its buffer binds (`EmitVertexBuffers`/`EmitIndexBuffer`) and its
  `bindPipeline` + `drawIndexed` → the draw lands in a command buffer with no index buffer bound.
- **The Bloodborne port found and fixed exactly this in 0.3 (`4d4d208`)**: drain inside the loop, per command, with a
  comment naming "null chunk crashes …, lost chunks, hangs". Its `WaitHostCopies` has no re-kick: root cause fixed.

**Fix L5 (`bc0e1d6`):** drain before every queued command (Bloodborne's change, attributed). **`684cd8f` reverted
(`a07f709`):** under the race its re-kick handed stage B's chunks to the recorder after `SyncRecording`, into a command
buffer being ended (could turn the hang into the crash); with the race fixed it has no job. Built clean 04:17,
installed. Test T-L5: Graveyard idle, two-stage pipeline **on**, 15+ minutes, more than one session.

**T-L5 session 1 (2026-10-18 10:29-10:48, the user, from `research\tools\launcher.cmd`):** build `bc0e1d6`,
two-stage pipeline on (105+ `Draw pipe:` lines), 4K boot, console, Graveyard. **No fault, no freeze in ~19 minutes,
clean exit** (the user: "a pretty long run, no crashes"). Log [data/t-l5-pipe-on-2026-10-18.log](../data/t-l5-pipe-on-2026-10-18.log).
Pacing over the run (229 windows of 5 s): FPS min 34.8 / p10 91.4 / median 102.3 / p90 133.4; frame-time stddev
median 1.95 ms; p99 median 13.53 ms, max 39.68 ms. Against the pipe-off run in the same scenario (median 85.2 FPS,
p99 16.8 ms, worst p99 74.7 ms): ~20% faster with better p99, a bit more spread (frames over 1.5x median). The fix's
own cost: `commands` drains ~37/s, 0.1% of stage A. Before-fix pipe-on stats for this scenario do not exist (those
runs froze / crashed, scripted runs had no stats then). One more session before calling it verified.

Secondary path (not fixed, lower likelihood: it exists with the pipe off too, which ran clean): stage B faulting on a
guest read between its buffer binds and the draw (motion-vector hashing of bone palettes / indices,
vk_rasterizer.cpp:1049, 1070-1080, only for motion draws) runs the readback inline. Option: emit the vertex / index
binds after that block. Optional diagnostic: Bloodborne's `ProducerScope` check (two threads in the scheduler).
