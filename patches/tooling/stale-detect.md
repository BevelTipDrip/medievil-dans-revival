---
id: stale-detect
title: "GOW3_STALE_DETECT: how many frames the game is ahead of stage B for every recorded frame (frames shown out of order, issue #5)"
digest: "Dev build, GOW3_STALE_DETECT=1 (=2 without thumbnails, for timing); its flip-trace rows hold values, not times: frame tools must skip rhi_frame and lag rows."
area: tooling
status: diagnostic
platforms: all
default_windows: off
default_deck: off
origin: ours
class: G
commits: []
files:
  - gpu/shim/gow3_stale_detect.h
  - research/tools/camera_cadence.py
  - gpu/shim/gow3_flip_trace.h
  - gpu/shim/gow3gpu.cpp
  - gpu/shadps4/video_core/amdgpu/liverpool.cpp
  - gpu/shadps4/core/libraries/videoout/driver.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp
  - gpu/shadps4/video_core/renderer_vulkan/vk_presenter.h
  - research/tools/flip_order.py
symbols:
  - Gow3StaleDetect
  - OnDecodeFrameEop
  - OnRecordFrameEop
  - OnFlip
  - Report
  - GameFrame
  - NoteValue
  - Thumbs
  - AddThumb
  - FlushThumbs
  - RecordThumbnail
  - SetThumbTag
switches:
  - GOW3_STALE_DETECT
tests: []
docs:
  - design-stale-read-detector.md
  - study-eop-wait-site.md#31-the-transient-chunk-pool-guest-0x5805e70
depends_on:
  - "[[flip-trace]]"
related:
  - "[[early-frame-eop]]"
  - "[[decode-pacing]]"
  - "[[drain-hybrid]]"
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
- UE4's View buffer (3,296 bytes, frame number at 2140), from `Rasterizer::ObserveFrameMap` (so only with a temporal
  upscaler on, DLSS / FSR, or `GOW3_UE4_FRAME_MAP=1`): per recorded frame `view_bound` (the copy the GPU reads: the
  constant ring's snapshot taken at decode, or guest memory at stage B off the ring, `view_ring`), `view_guest` (guest
  memory at stage B), `view_min` / `view_max` over the frame's draws. flip_order.py shows them as offsets from the
  run's usual View - RHI difference.
- The whole View buffer per frame (both copies) to `<trace>-views.bin`; `research/tools/view_track.py` derives the
  camera's world position from its world-to-clip matrix (the smoothest 64-byte slot) and flags steps against the
  camera's course.
- `TextureCache::RefreshImage` of an image the GPU draws into (render / depth target or GPU-modified): counted per
  frame (`gpu_image_refresh` row) and logged with address, size, format, why (CPU dirty, maybe CPU dirty, ...) and the
  caller. Such an upload replaces the GPU's picture with guest memory's older copy (the u3-dlaa-2 note in
  vk_ue4_upscaler.cpp: "the picture snapped back again and again in pans").
- `GOW3_STALE_DETECT=2`: the View buffers and lag rows without the thumbnails (no per-frame GPU readback: timing
  captures).
- View buffer fields located 2026-12-02 (run 3's buffers against its uneven frame intervals, correlation 0.955):
  GameTime at byte 2120, RealTime 2124, the previous frame's at 2072 / 2076; their change per frame is the game's
  DeltaTime. `research/tools/camera_cadence.py <trace.csv>`: per frame the game's dt, the camera's yaw / pitch /
  movement steps and our present / submit gaps; odd / even averages (a 2:1 alternation) and which frame's dt the yaw
  step follows (run 3: movement its own frame's, yaw the previous frame's, +0.40).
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

- Run 1 (2026-12-01 02:59, trace 025937, 60 Hz, VSync on from ~45 s): lag never above +2 (3,954 frames at +1). The
  user saw frames out of order in the thumbnails (flips 2954/2955, 2960/2961, ...): the frame before each missed
  refresh (34.6 ms) holds content 2-3 frames ahead, all at lag +1. UE4's 4-frame pool reuse is not the cause.
  flip_order.py (spectral): 204 of 2,202 distinct pictures out of order. View-frame rows added after this run.
- Run 2 (2026-12-01 03:40, trace 034053, VSync on, DLSS): lag max +2; 259 of 2,204 distinct pictures flagged (the
  user: many more missed); every frame's draws used its own View frame number (ring snapshot = guest at stage B).
  The user: the skeleton's cycle snaps with a still camera, and the bug also exists with UE4's own TAA: whole
  pictures from another time, not stale camera data. The View capture and the refresh hook came after this run.
- Run 3 (2026-12-01 21:08, trace 210807, VSync on, DLSS, intro movie into the pan): lag max +2; 32 GPU-drawn images
  re-uploaded, 31 of them at start-up (frames 1-58): not the cause. The camera from the GPU's View copy (WorldToClip at
  byte 64; byte 2240 is the jitter cycle, not a camera) never steps back along its course, and guest memory at stage B
  held the same camera every frame. **Cause found (issue #5's 'out of order' frames in the pan):** the game's frame
  intervals run in a 6-frame cycle (5, 14, 10, 18, 18, 35 ms; mean 16.7) with VSync on at 60 Hz. The camera's
  movement per frame follows the interval of the frame 3 back (correlation 0.95, ~1.1 units per ms); its yaw does not
  (0.01): the game turns the camera a frame behind its movement, so the long frame moves without turning and the
  short one after it turns ~1 degree left, then slightly right (the user's side-by-side image: the view snaps left
  and re-exposes a gravestone; never with steady pacing). Every frame is shown 16.7 ms, so it reads as jumps back.
  The fix: even frame starts for the game (what Reflex gives on NVIDIA). The intro movie's m -> m+6 frames are a
  separate, real out-of-order (AvPlayer buffer reuse, not yet fixed).
- Run 4 (2026-12-01 22:28, trace 222838 + research-data/wait-trace-run4.csv, VSync on, 60 Hz): the uneven intervals
  run through the whole run (movie and menu too; the pan only shows them). Slow (> 25 ms) vs normal frames, wait ms per
  frame: game thread (main) event wait guest+0x70df3a 33.9 / 9.3; RenderThread 1 guest+0x70e02c 35.8 / 9.7;
  RHIThread mutex guest+0x6795a1 31.4 / 9.0; SubmitGPUCommandsAsyncTask equeue guest+0x68af47 (frame N-1's EOP label,
  ident 64) 31.7 / 9.2; RHIFrameOffsetThread VideoOut equeue guest+0x69eb0c 36.4 / 10.4. So the game starts a frame when
  we signal the previous one's EOP, which follows stage B, which follows the presents. Flip trace: present_start
  gaps 13.3, 13.4, 18.0, 34.6, 5.7 ms per cycle; the ~13 ms between release and present_start is acquireNextImage
  (FIFO, minImageCount + 1 images). The pipeline makes frames in ~13.4 ms, our limiter is off (VSync on at the refresh
  rate: issue #3's rule), and FIFO brakes in bursts: the 74-vs-60 beat is the 6-frame cycle.
- Built 2026-12-01 (dev exe). flip_order.py checked on the user's recording converted to thumbnails
  (20.5-21.6 s of the pan): every third frame out of order, as the frame-by-frame analysis found.
