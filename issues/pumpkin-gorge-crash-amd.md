---
id: pumpkin-gorge-crash-amd
kind: issue
title: "Crash in Pumpkin Gorge after the growing mushrooms (AMD RX 9070, 2.5.1) (issue #13)"
state: open
opened: 2026-12-16
updated: 2026-12-16
aliases:
  - issue #13
---
## Now (2026-12-16)

GitHub issue #13 (2026-12-01): launcher 2.5.1, Windows (build 26300), RX 9070, game CUSA12982 01.02, 1080p 100 %.
The reporter (the same person as issue #7, [hall-of-heroes-crash-amd](hall-of-heroes-crash-amd.md)) attached four
crash dumps. Read 2026-12-16: four crashes, four different places, each an access violation on a wild pointer
(Evidence). That is the pattern of memory being corrupted before the crash, not of one bug at one place. Not
established what corrupts it: the reporter's hardware (RAM / CPU stability), or a wild write of ours that only shows
on that system (same GPU family and driver in all four; no other report of random crashes so far).

Next: ask the reporter (the user's reply on the issue) whether other games crash, whether a memory test is clean and
whether the system is overclocked or undervolted (PBO / Curve Optimizer / XMP), and for a run of a current build.
On our side nothing to fix yet. The user played part of Pumpkin Gorge on 2026-12-16 (NVIDIA, dev build) without a
crash.

## Evidence

Dumps: `D:\MediEvil-archive\research-data\issue13\dumps` (from the issue's `crashdumps.zip`); cdb `.exr -1; .ecxr`.

| Dump | Uptime | Where | The pointer |
|---|---|---|---|
| 2026-11-23 21:46 (issue #7's crash, 2.4.0, game 01.00) | 29 min | guest+0x1024518, thread 0 | r13 = 0x07000010217ac880: a heap address with 0x07 in the top byte |
| 2026-11-27 06:19 | 46 min | guest+0x5cc7a94 (past the code: a jump into data), thread 0 | - |
| 2026-11-27 06:48 | 26 s | libwinpthread+0x3583, thread 0 | rax = 0x52574c4f434b4c56 (text "VLKCOLWR": a lock object's bytes used as a pointer) |
| 2026-12-01 03:56 (this issue, 2.5.1, game 01.02) | 14 min | guest+0x118eb0e, a TaskGraphThread | rax = 0x40000000265f30a0 read from an array element ([r9+0x1c0+8]) |

The 12-01 site in the 01.02 image (same bytes as CUSA11227 01.02): function 0x118e9e0 walks a bit array and reads
a pointer per set bit, `test byte ptr [rax+0x74], 8`; called from 0x1190d30 (0x1190e58), from 0x1190b6d. The
function was not identified.

## Timeline

- 2026-12-01: reported; dumps received.
- 2026-12-16: dumps read: four different wild-pointer crashes from one reporter.
