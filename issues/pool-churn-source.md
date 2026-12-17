---
id: pool-churn-source
kind: issue
title: "Pool churn at its source: the game re-locks over-sized buffers every frame (UI, temp blocks, landscape, particles)"
state: in progress
priority: high
order: 0
opened: 2026-12-16
updated: 2026-12-16
aliases:
  - level 2
  - pool churn
  - slate prealloc
cards:
  - "[[slate-prealloc]]"
  - "[[temp-pool-keep]]"
  - "[[heightfield-stride]]"
  - "[[lock-range]]"
  - "[[upload-hash]]"
---
## Now (2026-12-16)

Three source fixes are built, off by default, and on in the user's setup (extra-env.txt): `GOW3_SLATE_VERTICES=100`
([[slate-prealloc]]), `GOW3_TEMP_POOL_KEEP=1` ([[temp-pool-keep]]), `GOW3_HEIGHTFIELD_STRIDE=1`
([[heightfield-stride]]). The user judged the state with the first two "a good state" (checkpoint 2, tag
`checkpoint-20261215-pool-churn`) and the run with all three "very very good, almost always holding the cap in the
0.1% lows except when new shaders were being cached" (dev build). Branch `pool-churn-source`.

2026-12-16 (0c790557): the three fixes, upload hashing and frames queued 2 are defaults (the user's decision); the
switches are on the launcher's Performance page. Built, release and dev exes 02:13; not run yet in that form.

2026-12-17: merged into `deck-lab` (4986852, version 2.5.3) and drafted as release 2.5.3 on GitHub (draft, not
published): `MediEvil-Windows-x64.zip`, `MediEvil-Linux-x64.AppImage`, `MediEvil-Linux-x64.tar.xz`, the source
archive; notes in docs/data/release-notes-2.5.3.md. Awaiting the user's review.

Left:
1. (Done: defaults, see above.) Was: decide the defaults (each is a switch today) and how they ship: the two eboot patches have 01.02 addresses only;
   01.00 is not analysed. `GOW3_SLATE_VERTICES` is an ini value and works on both.
2. A release-build run with the frame trace on for numbers (all judging so far was in the dev build).
3. Not tested on the Deck / Linux.
4. GPU particle scratch buffer (1 MiB, relocked whole when the simulation has work): identified, no safe shrink
   (one user writes without a size check). First: the lock's true caller and the bytes that user writes, from a dev
   run (the lock's return address is 0x80 above the stack slot that holds guest+0x687a8e).
5. [[lock-range]] (the lock sized to the requested range): experiment, off; the three-write version ran without
   corruption but had 2 audit mismatches in 88,626 and the hash skipped less. Cause of the mismatches open.
6. The slate buffer still grows with the heaviest menu shown (about 300 KiB a frame after long menu use).

## Evidence

The measurements, static findings and runs are in [graveyard-static-jitter](graveyard-static-jitter.md) (2026-12-15
and 2026-12-16 entries) and on the four cards. Static outputs: `research-data/ghidra/pool/` (01.02 project).

## Timeline

- 2026-12-15: caller table names the Slate lock; slate-prealloc and temp-pool-keep built and run; checkpoint 2.
- 2026-12-15 23:08: lock-range first version corrupts rendering (zero-size blocks); cause found; second version.
- 2026-12-16: heightfield-stride built and run (three levels, audit clean).
