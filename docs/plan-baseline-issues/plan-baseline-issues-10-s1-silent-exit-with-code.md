Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 10

## S1. Silent exit with code 5 at startup (2026-10-18 12:53, once)

**Status 2026-11-16 (read-only history by an agent; plan-work-queue.md S1 row has the details):** 16 occurrences
10-18..11-15, all `libwinpthread-1.dll+0x3583` (`pthread_mutex_lock+0x33`, null object or null vtable slot); since `513ca7f`
the port's crash handler catches them (exit code 3, dump in `user/crashdumps`), so WER and the event log no longer show them.
Last one 2026-11-15 15:58; 27 clean launches since. Likely made rarer by `e12ffaa`'s boot timing change, not fixed: watch
for exit code 3 with `libwinpthread-1.dll+0x3583` in the run log's fault report. The 11-08 23:49 crash once counted here is
DLSS (`_nvngx.dll`), not S1.

First launch of the R2 + R3 build (`2097554`, run `t-r23`): the process exited with code 5 about 8 s in, right
after `Runtime: mapped flexible memory 0000001201000000, size=6291456` — where a good run goes on with the PSN toolkit
(`libSceNpToolkit2`) creating `Toolkit::NP::Main` / `Notifications` / `AbortThread`. No fault report, no dump, no
error line, no `The game exited` line from run.py. The runtime has no `exit(5)` (probably the game or the toolkit
giving up after an error). Log [data/t-r23.log](../data/t-r23.log). The immediate retry (`t-r23-retry`) started
normally. Not seen in the ~12 launches before R2 / R3: **watch every launch**; if it repeats, start with R2 and R3
reverted one at a time.

**Again 2026-10-19 17:47 (run `t-d1-unmap-discard`, build `057afc6`):** a silent exit 5 s into boot, later than the
first: after `SystemEventGatherThreadPS4` (where a good run opens the shader archives next). No fault report, no
dump, no `The game exited` line. The build's changes (buffer downloads, slow-frame stats) do not run that early.
Log [data/t-d1-unmap-discard.log](../data/t-d1-unmap-discard.log). Two in ~40 launches: intermittent, at boot.

**Third, 2026-10-20 22:17 (run `t-hz4h-stage-b-core`, build `e46dede`, `GOW3_STAGE_B_CORE=1`):** exit 5 about 5 s
in, after the PSN toolkit threads, `PoolThread 6-9` and the `overbite/intermediate/shaders` opens. Stage B had just
been given its own core (CPU sets) at GPU start; whether that changed the boot timing is unknown. Log
[data/t-hz4h-stage-b-core-s1.log](../data/t-hz4h-stage-b-core-s1.log). Three in ~60 launches.

**Fourth, 2026-10-21 01:14 (run `t-z1-baseline`, build `8acd280`, defaults only):** exit 5 about 65 s in, not at boot
(the log ends in a ~0-draw stall report): the user: **when loading a save**, a first for S1. Log [data/t-z1-baseline-s1.log](../data/t-z1-baseline-s1.log).
Four in ~65 launches; not tied to one change.

**The fault, found 2026-10-30 15:45 (run `t-lab-1-premerge-check`, build `d8cd481`, ~6 s in, after `PoolThread 6-9`):**
S1 is not a silent exit. Windows Error Reporting logs each one (Application log, event 1000 / 1001): **access
violation `0xc0000005` in `libwinpthread-1.dll` at offset `0x3583`**. All 8 runtime crashes since 2026-10-18 are
this (10-18, 10-19, 10-20, 10-21, 10-23 ×3, 10-30); one other on 10-23 was in `ntdll` at `0xe7880`. The offset is
`pthread_mutex_lock`+0x33, `call *0x10(%rax)`. winpthread keeps a pointer to its mutex object in the
`pthread_mutex_t`. `pthread_mutex_lock` loads it (not 0, not a static-initializer value ≥ -3), then calls through
that object's vtable. So **a lock on a `pthread_mutex_t` whose contents are garbage**: destroyed and freed, never
initialised, or overwritten. The "exit code 5" is how the runner reports the crash. Upstream has no fix (checked to
1.3.8). Next: the lock sites in `runtime_mutex.c` (guest `scePthreadMutex*` mapped to winpthread, destroy vs. a
late lock), and a crash dump (WER LocalDumps needs admin: the user runs it). Retry after an S1: it boots normally. **Again 2026-10-30 19:47** (`t-sb0-counters`, build `ae09fcc`, ~5 s in, after `PoolThread 6-9`, the same offset): two in ~9 launches today; the boot point matches 15:45 exactly (right after the game creates PoolThread 6-9).

**Again 2026-11-08 01:12** (PC, deck-lab build `a75f7a0`, the first start with the new graphics settings; log
[data/t-s1-20261108-boot.log](../data/t-s1-20261108-boot.log)): the same fault (`read access to 0x10 at libwinpthread-1.dll+0x3583`,
from `medievil-runtime.exe+0x519be` called from guest offset `0x5cc9d47`), at boot after the online services start and
flexible memory is mapped. **This time with a crash dump** (the port's handler: `user/crashdumps/medievil-20261108-011208-1140.dmp`,
type 0x1065): the mutex and its caller can now be read in WinDbg (research/tools/windbg.ps1).

**Again 2026-11-08 23:49** (PC, deck-lab build `10a15cc`, run `u4-dlss`, 1.0 game): exit code 5 at boot, the log ends
mid-line right after `Toolkit::NP::Main` and the flexible memory maps (the same boot point); no crash dump (the
WER dialog did not show either). Log [data/t-s1-20261108-u4.log](../data/t-s1-20261108-u4.log) (the U4 run is the
next launch).
