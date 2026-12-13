---
id: s1-boot-crash
kind: issue
title: "S1 boot crash (~1 in 8 launches): pthread_mutex_lock on a garbage mutex"
state: done
opened: 2026-10-18
updated: 2026-12-13
aliases:
  - S1
cards:
  - "[[crash-dump]]"
  - "[[cond-precise-timeout]]"
docs:
  - plan-baseline-issues.md
---
## Now (2026-12-13)

Done (the user, 2026-12-13): several causes were found and fixed (e12ffaa; 8e4b78d GuestMutex spans the PS4 mutex
struct's first 0x40 bytes; 604fc6d destroy claims the handle atomically) and boot crashes essentially no longer happen
("99.9% fixed by the patch"). This record was a catch-all for boot crashes of unknown cause: a new boot crash gets
a new record. No card covers 8e4b78d / 604fc6d yet (coverage gap).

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
- 2026-12-13 (the user): several boot crash causes solved; it never really happens now; s1-boot-crash was a catch-all for unknown-cause boot crashes, about 99.9% of them fixed by the patch.
