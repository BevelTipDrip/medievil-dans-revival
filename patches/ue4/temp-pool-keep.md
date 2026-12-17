---
id: temp-pool-keep
title: "Temp-block pool: GOW3_TEMP_POOL_KEEP keeps the game's temporary GPU blocks 127 frames instead of 6 (experiment)"
digest: "Experiment, off unless set, 01.02 only: three cmp immediates in the RHI temp-block pool's frame-end sweep (6 -> 0x7f) so idle 8 MiB temp blocks are not freed and re-committed a few frames later. Run once (2026-12-15): temp-pool commits 47 -> 3.3 a second, no memory stop in 13 min."
area: ue4
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - 0c790557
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
checked: 2026-12-16
---
## What it does

**Default since 2026-12-16 (0c790557, the user's decision):** the patch is `isEnabled="true"` under the name
"Temporary GPU memory blocks kept longer (CPU)" and shown on the launcher's Performance page (BUILTIN_PATCH_ROWS).
`GOW3_TEMP_POOL_KEEP=0 / 1` still forces it. 01.02 only; it applies on the Deck too and was not run there.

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
- Run 2026-12-15 18:38 (dev 6789bcb, 12 min 54 s: menu, map, Graveyard; both log lines present, exit 0, no audit
  mismatch, no out-of-memory stop). Temp-pool commits 2,533 (1,569 MiB) in 774 s = 3.3 a second and 2 MiB/s,
  against 7,785 (15,002 MiB) in 165 s = 47 a second and 91 MiB/s at 17:57. Heavy Graveyard view held 600 s:
  stage B game frames over 4.6 ms 0.0-0.3% per 10 s block, stage B busy about 3.27 ms at 1,655 draws. The user: a
  further improvement. Caller table full (492,399 calls not counted): totals are lower bounds.

- Steam Deck 2026-12-16 (release AppImage 3e0153a, game 01.02, the user's Deck settings: 60 FPS limit, render scale
  70 %, frames queued 2): run 1 with the three pool fixes (log docs/data/deck-pool-fixes-1.log: UI buffer line, both
  eboot patches in the patch list, no fault / assertion line), run 2 with `GOW3_UPLOAD_HASH=1` added
  (docs/data/deck-pool-fixes-hash-1.log). The user: "Everything looks like it worked"; the Deck "performs fairly
  well right now" and gets targeted patches later. Release build: no audit, no frame figures.

## History and pitfalls

- Not established: why blocks go idle for more than 5 frames and are needed again.
