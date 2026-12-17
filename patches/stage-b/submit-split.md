---
id: submit-split
title: "GOW3_SUBMIT_SPLIT: stage B submits what it has recorded once during the frame (experiment)"
digest: "Experiment, off: splits only between draws with no pass open; relies on Flush as the full state reset; built 2026-12-13, not measured"
area: stage-b
status: active
platforms: all
default_windows: off
default_deck: off
origin: ours
class: G
commits:
  - fd0770a9b9
files:
  - gpu/shim/gow3_submit_split.h
  - gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_draw_pipe.h
  - gpu/shadps4/video_core/amdgpu/liverpool.cpp
symbols:
  - Gow3SubmitSplit
  - Due
  - NoteSplit
  - NoteFlip
switches:
  - GOW3_SUBMIT_SPLIT
tests: []
docs: []
depends_on:
  - "[[lineage-draw-pipe]]"
  - "[[lineage-recorder-fences]]"
conflicts_with: []
supersedes: []
related:
  - "[[frame-cost-dropped-ideas]]"
  - "[[frames-queued-2]]"
  - "[[decode-pacing]]"
  - "[[early-frame-eop]]"
  - "[[R1-readback]]"
  - "[[stage-b-core]]"
checked: 2026-12-13
---
## What it does

`GOW3_SUBMIT_SPLIT=<percent>` (1-95, read once; unset or 0: off, the default). Stage B counts draw packets since
the last flip (`Gow3SubmitSplit::Due`, top of `Rasterizer::RunDrawPacket`). Once a frame, at the first draw packet
after `percent` of the previous frame's draw packets and only while no render pass is open
(`!scheduler.IsRendering()`), it calls `Scheduler::Flush()`: what is recorded so far is submitted and a new command
buffer begins. `SignalFlip` (stage B) sets the next frame's threshold (`NoteFlip`). With it on, the log has
"Submit split: once a frame at N% of the previous frame's draws".

Purpose (issue [[graveyard-static-jitter]]): today the whole frame is submitted at the flip
(`Presenter::PrepareFrame`), so a late stage B frame leaves the GPU idle one for one. With the head of the frame
queued early the GPU has work in hand when it finishes the previous frame.

## Invariants

- The split happens only between draw packets with no pass open, so it adds no pass break. A frame whose pass is
  never closed after the threshold is not split.
- It relies on `Scheduler::Flush` being a complete state reset: every draw records its own pipeline, vertex, index
  and descriptor binds (`DrawRecord`, `EmitVertexBuffers`, `EmitIndexBuffer`, `Pipeline::BindResources`) and
  `AllocateWorkerCommandBuffers` invalidates the dynamic state. A bind memo that skips re-recording across draws
  would break under the split (and under the existing mid-frame flushes).
- `SubmitExecution` waits for the recorder (`SyncRecording`) and the host copies (`WaitHostCopies`) on stage B:
  the split costs stage B that wait plus `vkQueueSubmit` (flush to submit returned: median 60 us, p90 102 us,
  2026-12-13).
- Labels are written at record time under the copy model, so the earlier submission does not move a guest-visible
  write. Not checked for the Deck switches (decode pacing, early frame EOP): keep it off there until read through.
- The state in `gow3_submit_split.h` belongs to stage B only (no atomics).

## Interactions

- frame-cost-dropped-ideas: "mid-frame split submits" were dropped on a trace replay (+1.2% mean, lows unchanged,
  "equals frames_queued=2"). This build exists to measure that against the 2026-12-13 captures, which show the GPU
  idle before the flip at the cap. If the lows do not improve, remove the code.
- frames-queued-2: the split adds no frame of lead or latency; the frames-ahead wait in `PrepareFrame` is unchanged
  and uses the tick of the frame's last submission.
- R1-readback, OnSubmit on stage B: these already flush outside the flip; the split is a third such point.

## Evidence

- Built 2026-12-13 22:53 (release and dev). Not run.

- Steam Deck 2026-12-17 (release AppImage c711939, `GOW3_SUBMIT_SPLIT=50` with upload hashing on; log
  docs/data/deck-split-1.log has the "Submit split: once a frame at 50%" line): the user: "not a win for the deck".
  Removed from the Deck's extra-env.txt. No numbers. A Deck-specific session is planned before the next major
  release (the user).

## History and pitfalls

- 2026-12-13: design agreed with the user as an experiment behind the switch; judge by GPU idle per frame in late
  stage B frames, presents over 4.6 ms, the 0.1% low, and GPU busy / stage B busy per frame (the split's cost).
