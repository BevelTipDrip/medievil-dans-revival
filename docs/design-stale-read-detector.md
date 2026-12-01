# Design: stale-read detector (frames shown out of order, issue #5)

Branch `stale-read-detector` (from `p20-pacing` 2af8c83). Status: design, for the user's review. No code yet.

## What we know (2026-12-01)

- The user's ShadowPlay recording (`medievil-runtime.exe 2026.12.01 - 01.43.42.01.mp4`, VSync on, 60 Hz, HDR10,
  DLSS) shows frames out of order, in a fixed rhythm:
  - intro movie (`gameintro.mp4`, 30 fps, matched frame by frame against the source file): every third movie frame m
    is shown as m+6, then the screen steps back 5 frames (`1074 → 1069, 1070 → 1077 → 1072, 1073 → 1080 ...`);
  - real-time pan (from ~16 s): the shown images form two interleaved sequences. A frame shown for one refresh holds
    content the main sequence reaches ~0.067 s (about 3 game frames) later.
- The flip traces of the same runs: every flip presented in `flip_arg` order, none repeated, dropped or skipped. The
  presenter's frames wait for their present before reuse. The flip and its copy (`SignalFlip` → `PrepareFrame`) run
  in stream order on the draw recording thread; DLSS's display images are per display buffer, written in order.
  So frames leave the port in order: the content is already wrong when a frame is drawn.
- The user's switch tests: early frame EOP and decode pacing off: no visible change. Those two and Stage A's hybrid
  wait off: almost gone (at least one still seen). Reflex: rare. More frames queued or VSync on: worse. Seen on the
  Deck and in SDR too.

## Hypothesis

Stage B reads (copies) guest memory when it records a draw, not when the game submitted it. UE4 reuses its
per-frame memory by frame count, not by our signals (study-eop-wait-site.md section 3):
- the transient chunk pool (guest 0x5805e70): per-draw constant buffers (`$Globals`, the camera among them), LCUE
  resource tables, texture-update staging. 4 frame slots: a slot's chunks are written again 4 RHI frames later;
- render-thread allocations (texture staging) are used one frame after their slot: 3 frames of margin [inferred].

If stage B records frame X while the game is already at frame X+4 (X+3 for render-thread data), frame X is drawn
with later data: a later camera, the "newer frame" the user sees. The three switches let the game run further ahead
of stage B; with them off a lag spike can still exceed the margin. The movie: AvPlayer hands a frame's buffer back
to the decoder when the game asks for the next frame, and the decoder rewrites it at once; if stage B reads it later,
it gets frame m+6 (six buffers in flight) [inferred: the pool size is not logged yet].

The study planned the check that tests this ("lag at slot reuse", section 6.2) but never ran it.

## The detector (`GOW3_STALE_DETECT=1`, dev build only)

Off: one constant read at start, no other work (native-diagnostics rule). Release builds: compiled out
(`GOW3_DEV_TOOLS`). Output goes into the flip trace (per frame, already the per-run CSV) and event-only log lines;
no periodic log.

### A. Frame lag at stage B (the cause, per frame)

- The game's RHI frame: the u32 at image + 0x58053c0 + 0x2d8 (`GGnmManager` frame number, study-hzb-double-buffer.md).
  Validated at start: at the first 8 frame EOPs decoded at stage A, the EOP's 64-bit data (the frame number,
  study answer 1) must equal or trail that value by at most 2. If not, one log line says so and part A falls back to
  stage A's decoded frame (a lower bound of the game's frame).
- Stage B's frame: the data of the frame EOP stage B records (`RunEventWriteEop` / `RunEarlyEopTail`, the
  `IsFrameEop` ones). Stage B is in frame X between EOP X-1 and EOP X.
- At stage B's first draw of frame X and at its EOP: read the game's RHI frame G. New flip-trace stages
  `lag_start` and `lag_end` (value G - X, in the `ns` column) tagged with frame X, and `eop_frame` mapping X to the
  `flip_arg` of the flip that follows it (to join with the presents).
- Log, event only: "Stale detect: frame X recorded with the game at X+n (n >= 3)" for the first 20, then powers of
  two; at exit, a histogram of `lag_end` (0..8+).

Prediction if the hypothesis holds: `lag_end` >= 4 (or 3) in the same rhythm as the video (every third frame with
VSync on in the intro), more often with the three switches on, rarely with Reflex.

### B. Content order per flip (the symptom, no camera needed)

- In `PrepareFrame`, after the copy into the frame image: a 192x108 greyscale reduction (one compute dispatch, or a
  blit to a small image) and a readback into a ring of host-visible buffers. Written by the existing flip-trace writer
  as a binary side file `flip-trace-<time>-thumbs.bin`: per frame `flip_arg` + 20,736 bytes.
- Analysis (`research/tools/flip_order.py`): the scripts used on the recording (`pan_place.py`: nearest neighbours
  among displayed images; the movie: matching against the source file). Each flip gets "in order", "ahead by n" or
  "behind by n". Joined with part A's lag by `flip_arg`.
- Cost while on: one small dispatch and a 20 KB readback a frame; for diagnostic runs only.

Pass: every out-of-order flip has `lag_end` >= 3 and in-order flips mostly do not. Fail: out-of-order flips with
low lag, which points somewhere else: then the next step is a page-level check (stage B copies of pages the game
wrote after the draw was decoded, through the write tracking).

### C. Movie buffers

- `AvPlayerSource::GetVideoData`: when a buffer goes back to the pool, a flip-trace stage `movie_release` (value: the
  movie frame's timestamp in ms) and stage B's frame at that moment. Log once the pool size the game asked for
  (`num_output_video_framebuffers`).
- With part B's thumbnails matched against the source movie, a movie frame shown as m+6 should line up with a buffer
  released while stage B had not yet recorded the frame that used it.

## Test plan (each run needs the user's go)

1. VSync on, 60 Hz, the user's usual switches (the three on): the intro movie into the pan. Expect: parts A and B
   agree, the rhythm visible in both.
2. The same with the three switches off: expect fewer high-lag frames, the out-of-order ones matching them.
3. Reflex on: expect lag <= 2, no out-of-order frames.

## What it decides

- Confirmed (lag >= reuse distance ⇔ out-of-order frame): the fix bounds stage B's lag against the game's reuse
  distance, either by holding the frame EOP the game waits on until stage B is within 2 frames (study fix B), or by
  copying the transient pool at decode (study fix A). The movie gets the same bound or its own hold, decided with C's data.
- Not confirmed: the page-level check before any fix.
