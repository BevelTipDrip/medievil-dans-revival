---
id: lock-range
title: "Buffer lock: GOW3_LOCK_RANGE makes the game's write-lock allocate only the locked range (experiment)"
digest: "Experiment, off unless set, 01.02 only, second version run once in the release build, picture right per the user, not yet audited: block size = offset + size in the RHI buffer write-lock PLUS xchg in the two render-thread lock thunks; the three writes only together (the first version without the thunks gave zero-size blocks and corrupted everything). Touches about 80 lock sites."
area: ue4
status: experiment
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
  - 8a869133
  - 99a48f10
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

- Run 2026-12-15 23:33 (second version, 99a48f1; RELEASE exe 12-14 20:49, 2 min 20 s, exit 0; log: 63 patch
  writes, "Buffer locks: only the locked range is allocated"): the user: "it looks like that worked" (picture
  right). No audit, caller table or frame rows in a release run, and no frame trace was written: no numbers yet.

- Run 2026-12-15 23:26 (second version, DEV exe 19:44, 6 min 49 s: menu, map, Graveyard, map, Sleeping Village;
  archived as run-20261215-233332; before the release run above). Audit: 88,624 equal, 2 different
  (0x2014673000: 2,133 bytes from +0x0, Graveyard; 0x2025783000: 47 bytes from +0x400, Sleeping Village); the
  runs without this patch had 0 different in about 180,000. Not established whether those are stale uploads (the
  hashing and small blocks that share pages) or an audit artefact. Pool owners (new table, nothing dropped): the
  Slate lock is no longer among the commits; the largest write-lock commits are guest+0xfb13d0 (103,094 commits,
  27.3 GiB, largest 1,664 KiB) and guest+0x11befc1 (35,155 commits of 256 KiB), not identified. Hash skip rate
  fell: in the Graveyard 200-410 KiB skipped of 870-1,890 checked a frame (about 92% skipped before), so
  670-1,480 KiB a frame was uploaded there; views not matched with earlier runs (the heavy view was not held).

- Found 2026-12-16 in the logs of the two runs with the second version: `vk_rasterizer.cpp:2861 BindBuffers:
  Clamped size from 1048576 to 421888 for stage ...` (393 lines in the 23:26 dev run, 42 in the 23:33 release run;
  none in runs without the patch). A shader buffer bound with the buffer's full 1 MiB while the game's block is
  now smaller: one concrete case of a consumer reading past the locked range (the 1 MiB size is the GPU particle
  scratch buffer's).

## History and pitfalls

- Hidden from players since 8a869133 (the user, 2026-12-16): the launcher leaves out every built-in patch
  whose name ends in "(experiment)" (`chosen_by_run_py`); `GOW3_LOCK_RANGE=1` in extra-env.txt still applies it.

- Rejected as built 2026-12-15 and removed from patches/MediEvil.xml, graphics_options.py, run.py and the tests
  (da33c2f on pool-churn-source). The earlier launches of dev 07d3494 (19:41-19:43) crashed in the dev caller
  table's stack scan, not in this patch.
- Cause found (static, 2026-12-15; both thunks disassembled again by Claude): five thunks reach the lock 0x687a40.
  The two that the first analysis checked (0x690c70 vertex, 0x6879f0 index; RHI slots +0x160 / +0x148; 10 call
  sites, Slate among them) arrive with ecx = Size, r8d = Offset. The render-thread variants (0x68c380 vertex, slot
  +0x468, 59 call sites; 0x690e10 index, slot +0x498, 11 call sites; arguments cmdlist, buffer, Offset = ecx,
  Size = r8d, Mode = r9d) do `mov r8d, ecx`: Size is thrown away and both registers hold Offset, which is 0 at
  every site found. So the patch asked for a block of 0 bytes there; the allocator 0x8e4440 gives an 8-byte slot
  in a shared 64 KiB chunk for size 0, and the caller wrote its whole buffer over the neighbouring blocks. That
  explains the damaged meshes, wrong quads, partial full-screen passes and the audit mismatches.
- Second version built 2026-12-16 (99a48f10, not run): direct jumps to 0x687a40 are exactly the five thunks and no table
  stores its address (checked in the image). The corrected patch: the same instruction at 0x687a78 plus `xchg r8d, ecx` (`41 87 c8` for `41 89 c8`)
  at 0x68c38b and 0x690e1b, all three together. Still open: whether any of the about 80 call sites writes or
  draws past the range it locks (none found passing 0 or a count as Size; not proven for each), and whether the
  port reads a buffer's full size past the locked range. Call sites: research-data/ghidra/pool/locksites.txt.

- An in-place lock for the Slate buffers (the +0x61 skip flag) was considered and not built: the game would
  overwrite vertex data that stage B has not copied yet.
