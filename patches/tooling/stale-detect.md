---
id: stale-detect
title: GOW3_STALE_DETECT: how many frames the game is ahead of stage B for every recorded frame (frames shown out of order, issue #5)
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: G
commits:
files: gpu/shim/gow3_stale_detect.h, gpu/shim/gow3_flip_trace.h, gpu/shim/gow3gpu.cpp, gpu/shadps4/video_core/amdgpu/liverpool.cpp, gpu/shadps4/core/libraries/videoout/driver.cpp, gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp, gpu/shadps4/video_core/renderer_vulkan/vk_presenter.h, research/tools/flip_order.py
symbols: Gow3StaleDetect, OnDecodeFrameEop, OnRecordFrameEop, OnFlip, Report, GameFrame, NoteValue, Thumbs, AddThumb, FlushThumbs, RecordThumbnail, SetThumbTag
switches: GOW3_STALE_DETECT
tests:
docs: design-stale-read-detector.md, study-eop-wait-site.md#31-the-transient-chunk-pool-guest-0x5805e70
depends_on: flip-trace
related: early-frame-eop, decode-pacing, drain-hybrid
checked: 2026-12-01
---
## What it does

Part A of design-stale-read-detector.md. For every frame EOP stage B records (frame X, the EOP's 64-bit data), it
reads the game's RHI frame (u32 at image + 0x58053c0 + 0x2d8, GGnmManager). `lag_end` = game frame - X at that EOP;
`lag_start` = the game frame at the EOP before - X. UE4 reuses its transient pool (per-draw constants, resource
tables, texture staging) 4 frames after a slot was written, so lag >= 4 (3 for render-thread data) means frame X was
drawn with a later frame's data.

- Flip trace (with `present_frame_trace=1`): rows `rhi_frame`, `lag_start`, `lag_end` tagged with the flip_arg of the
  flip that follows on stage B; **the ns column holds the value**, not a time.
- Thumbnails (part B, needs the flip trace): `PrepareFrame` reduces the prepared frame (the image the present blits,
  no overlay) to 192x108 by halving blits into RGBA8 images, reads it back when the frame's GPU work is done
  (`DeferPriorityOperation`) and a writer thread appends it as grey to `<trace>-thumbs.bin` with its flip_arg.
  `research/tools/flip_order.py <trace.csv>` marks each presented frame in order / out of order (the frames before
  and after are closer to each other than to it) and tables the out-of-order ones by `lag_end`.
- Log: the first 8 stage A frame EOPs against the RHI frame ("Stale detect: check n"); "frame X recorded with the
  game at +n" for n >= 3 (first 20, then powers of two); a histogram at exit.

## Invariants

- Dev build only (`GOW3_DEV_TOOLS`); off: one static constant per frame EOP and flip.
- If the RHI frame does not trail the decoded frame EOPs by 0..3 in more than 2 of the 8 checks, the game frame falls
  back to stage A's newest decoded frame EOP (a lower bound), and the log says so.
- Thumbnails cost a few small blits and a 83 KB readback a frame, and ~1.2 MB/s of disk at 60 FPS (a writer
  thread; past 4,096 queued records it drops and counts them, never blocks the GPU thread).
- Frame tools that read the flip trace's ns column as time must skip `rhi_frame`, `lag_start`, `lag_end`.

## Interactions

- flip-trace: the rows go into its per-run file, so `present_frame_trace=1` is needed for them (the log lines and
  the histogram do not need it).
- early-frame-eop, decode-pacing, drain-hybrid: each lets the game run further ahead of stage B; the user's
  2026-12-01 tests (all three off: out-of-order frames almost gone) are what this measures.

## History and pitfalls

- 2026-12-01: written for issue #5 after the frame-by-frame analysis of the user's recording (the intro movie and
  the pan): frames left the port in order, so the content was already wrong when drawn.
- Built into the dev exe only (`GOW3_BUILD=dev`, out/medievil-runtime-dev.exe; launcher: Development build).

## Evidence

- Built 2026-12-01 (dev exe); not run yet. flip_order.py checked on the user's recording converted to thumbnails
  (20.5-21.6 s of the pan): every third frame out of order, as the frame-by-frame analysis found.
