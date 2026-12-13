---
id: s1-boot-crash
kind: issue
title: "S1 boot crash (~1 in 8 launches): pthread_mutex_lock on a garbage mutex"
state: in progress
opened: 2026-10-18
updated: 2026-11-30
aliases:
  - S1
cards:
  - "[[crash-dump]]"
  - "[[cond-precise-timeout]]"
docs:
  - plan-baseline-issues.md
---
## Now (2026-11-30)

The queue (2026-11-17): last seen 2026-11-15 15:58, 27 clean launches since; likely rarer after e12ffaa, not fixed.
Not in the queue: code commit 8e4b78d (2026-11-25, "S1 boot crash: GuestMutex spans the PS4 mutex struct's first 0x40
bytes"; the same day 604fc6d, "Guest mutex / condition destroy claims the handle atomically"), and the 2.5.2
pre-release notes list an "S1 crash fix" (4b1a958, 2026-11-30). No card covers them. Whether it is verified
(crash-free launches since) is not recorded.

## Evidence

- Work queue row (history): "S1 boot crash".
- Dumps in D:\MediEvil-archive\crashdumps; WER ReportArchive; plan-baseline-issues.md S1.

## Timeline

- 2026-10-18 .. 11-15: 16 crashes found (signature c0000005 at libwinpthread-1.dll+0x3583, pthread_mutex_lock+0x33);
  since 513ca7f (10-30) the port's crash handler takes them.
- 2026-11-15: 4 in 25 launches; last at 15:58.
- 2026-11-16: 27 clean launches since (to 23:27); best guess e12ffaa made the race rarer.
- 2026-11-25: 8e4b78d (git log): fix built (no card).
- 2026-11-30: 2.5.2 pre-release notes: "S1 crash fix".
