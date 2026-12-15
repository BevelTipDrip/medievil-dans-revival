---
id: temp-pool-keep
title: "Temp-block pool: GOW3_TEMP_POOL_KEEP keeps the game's temporary GPU blocks 127 frames instead of 6 (experiment)"
digest: "Experiment, off unless set, 01.02 only: three cmp immediates in the RHI temp-block pool's frame-end sweep (6 -> 0x7f) so idle 8 MiB temp blocks are not freed and re-committed a few frames later. Built, not run."
area: ue4
status: experiment
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - 6789bcb
files:
  - patches/MediEvil.xml
  - scripts/graphics_options.py
  - run.py
  - tests/test_medievil_patches.py
symbols:
  - TEMP_POOL_PATCH
  - temp_pool_environment
switches:
  - GOW3_TEMP_POOL_KEEP
tests: []
docs: []
depends_on: []
related:
  - "[[slate-prealloc]]"
  - "[[upload-hash]]"
  - "[[M1]]"
  - "[[decommit-keep-access]]"
checked: 2026-12-15
---
## What it does

Eboot patch "Keep temporary GPU memory blocks longer (experiment)" (patches/MediEvil.xml, 01.02 only, off by
default; it is listed on the launcher's Patches page like every XML patch). `GOW3_TEMP_POOL_KEEP=1` / `0` in
extra-env.txt forces it (`graphics_options.temp_pool_environment`, log line "Temporary GPU blocks: kept 127 frames").

The Gnm RHI's temp-block pool (get: 0x697ca0, pool g+0x5805e70; classes 64 KiB, 512 KiB, 8 MiB) keeps blocks in
four frame buckets rotated at frame end by 0x68b360. A block idle for more than 5 frames is freed:
`sub edx,[lastUsed]; cmp edx,6; jb keep` at 0x68b42f, 0x68b4cf and 0x68b576. The patch changes the three immediates
to 0x7f. Main user: the per-frame temp ring allocator 0x680570 (single-frame uniform buffers and others), 8 MiB
blocks.

## Invariants

- Only a keep time changes; blocks idle for 127 frames are still freed.
- Cost: idle temp blocks stay committed (bounded by the peak blocks in use per frame times four buckets).
- Selecting the patch on 01.00 is refused by patches.py (no 01.00 entry: not analysed there).

## Interactions

- [[slate-prealloc]] removes the other per-frame pool churn (the UI buffer); judge each in its own run.

## Evidence

- Static: research-data/ghidra/pool/dec-7.txt. Original bytes checked against out/eboot.elf (`83 fa 06` at the
  three sites). Runs 2026-12-15 17:33 / 17:57: 4,651 / 7,785 temp-pool commits (14,100 / 15,002 MiB), about 380 KiB
  a frame on average.
- Not run yet with the patch on.

## History and pitfalls

- Not established: why blocks go idle for more than 5 frames and are needed again.
