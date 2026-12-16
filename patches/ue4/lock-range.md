---
id: lock-range
title: "Rejected: buffer lock: GOW3_LOCK_RANGE makes the game's write-lock allocate only the locked range (experiment)"
digest: "Experiment, off unless set, 01.02 only: one instruction in the RHI buffer write-lock (block size = offset + size, not the whole buffer), so the per-frame UI vertex / index locks stop committing and releasing a buffer-sized block. Rejected 2026-12-15: a screen-filling wrong triangle and flicker in the main menu; removed from the patch file. Do not retry as built."
area: ue4
status: rejected
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - 07d3494
files:
  - patches/MediEvil.xml
  - scripts/graphics_options.py
  - run.py
  - tests/test_medievil_patches.py
symbols:
  - LOCK_RANGE_PATCH
  - lock_range_environment
switches:
  - GOW3_LOCK_RANGE
tests: []
docs: []
depends_on: []
related:
  - "[[slate-prealloc]]"
  - "[[temp-pool-keep]]"
  - "[[upload-hash]]"
checked: 2026-12-15
---
## What it does

Eboot patch "Buffer locks take only the memory they ask for (experiment)" (patches/MediEvil.xml, 01.02 only, off by
default). `GOW3_LOCK_RANGE=1` / `0` in extra-env.txt forces it (`graphics_options.lock_range_environment`, log line
"Buffer locks: only the locked range is allocated").

The Gnm RHI's buffer lock 0x687a40 (vertex buffers through thunk 0x690c70, index buffers through 0x6879f0; in the
function rdi/r13 = buffer, edx/r15d = mode, r8d/r14d = offset, ecx = size) in write-only mode (1), unless the
buffer's skip flag (+0x61) is set, allocates a new GPU block with `mov esi,[r13+0x14]` (the buffer's whole size) at
0x687a78 and queues the old block for release. The patch writes `lea esi,[rcx+r8]` there (`42 8d 34 01`): the block
covers offset + size. rcx and r8 are not written between the function's entry and that instruction (disassembly
checked 2026-12-15).

Why: Slate locks its grow-only vertex and index buffers once a frame for the frame's vertices; the whole-buffer
block is committed, released at frame end and uploaded again by the port (cards slate-prealloc, upload-hash).
The allocator never releases a block of 32 KiB or less.

## Invariants

- Every write-only lock through 0x687a40 is affected, not only Slate's. The create-and-lock paths (0x6906c0,
  0x690ca0) are not.
- After a lock the block is new, so data outside the locked range was already undefined before the patch; with the
  patch it is outside the block (other allocations or released memory). A draw that reads past the locked range
  would read that. The port reads guest memory for uploads; ranges past the block must stay readable for it
  (kept pool views, card M1).
- A lock with offset + size = 0 would ask for an empty block (not seen in the code read; UE4 asserts Size > 0 in
  other RHIs).

## Interactions

- [[slate-prealloc]]: with this patch the buffer's size no longer sets the per-frame block, so the lowered
  minimum matters less; judge this patch with both as they are, then alone.

## Evidence

- Static only: research-data/ghidra/pool/dec-7.txt; original bytes `41 8b 75 14` checked against out/eboot.elf.
- Run 2026-12-15 23:08 (dev 4e2e33e, main menu only, 55 s): the user saw violent flicker; screenshot
  `Base Profile Screenshot 2026.12.15 - 23.09.09.27.jxr` shows the 3D scene intact and one large translucent
  triangle from the top-left corner to mid-screen (half of a screen-space quad with wrong vertices). Two
  "Upload hash audit: MISMATCH" lines (0x2000865000, 0x200086f000). Switch removed from extra-env.txt after it.

## History and pitfalls

- Rejected 2026-12-15 and removed from patches/MediEvil.xml, graphics_options.py, run.py and the tests (the
  commit after 4e2e33e on pool-churn-source). Cause not established. Two candidates, neither tested: (a) some
  caller draws vertices outside the range it locked, which the whole-buffer block used to cover; (b) blocks of
  32 KiB or less are never released and are reused at once, so the game rewrites a block before stage B has
  copied the previous frame's data from it (the same hazard as an in-place lock), which would also explain the
  audit mismatches. The earlier launches of dev 07d3494 (19:41-19:43) crashed in the dev caller table's stack
  scan, not in this patch.

- An in-place lock for the Slate buffers (the +0x61 skip flag) was considered and not built: the game would
  overwrite vertex data that stage B has not copied yet.
