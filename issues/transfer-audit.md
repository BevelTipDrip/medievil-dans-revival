---
id: transfer-audit
kind: issue
title: "Transfer audit: uploads and copies back that need not happen (dead readbacks, redundant uploads)"
state: queued
order: 2
opened: 2026-12-04
updated: 2026-12-05
aliases:
  - transfer audit
cards:
  - "[[new-images-undefined]]"
  - "[[park-unmapped]]"
  - "[[D1]]"
  - "[[gpu-write-twins]]"
  - "[[fault-page-download]]"
  - "[[S2]]"
  - "[[perf-diag]]"
docs:
  - plan-gpu-profiling.md
  - study-perf-deepdive-20261123.md
---
## Now (2026-12-05)

Queued as item 2, after frame pacing (the user, 2026-12-04). The port keeps the game's unified-memory view and decides
per transfer whether to copy. Plan: two dev-only counters, off by default: (a) dead readbacks, whether the game reads
each published image readback before the next copy or a free (bytes copied back against bytes read, by image; classes
never read get skipped like tiled targets); (b) redundant uploads, a hash per upload against the previous one for that
range, by the game instruction that dirtied the page. Then one dev run (GOW3_FRAME_STATS + GOW3_PERF_DIAG: a calm
area, a heavy level, a fight), rank by bytes and pass breaks, propose a fix per item. With P8, P9, P14 (their own
records). No counter recorded as built.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Current order" item 2 (2026-12-04).
- plan-gpu-profiling.md, BAR writes (run 3, 2026-12-05): ~6.2 MB a frame of CPU writes into VRAM, ours; relevant where
  the CPU limits (the Deck): the redundant-upload counter.

## Timeline

- 2026-11-24: the deep dive's P16 asks which tiny linear readbacks the CPU ever reads (measure-first).
- 2026-12-04: the user's current order: the transfer audit next after frame pacing; existing skips listed (new /
  parked targets, unmap discard D1, write twins, no-GPU-byte pages, S2, tiled targets never read back, buffer
  readbacks Relaxed).
- 2026-12-05: BAR writes measured on branch gpu-profiling (run): not behind the lows at the GPU-bound Graveyard spot;
  the redundant-upload counter matters where the CPU limits.
