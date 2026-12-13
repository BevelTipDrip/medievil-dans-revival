Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 09

## C1 next: catch it when it happens

The crash is rare and timing-dependent, so reproduction runs are unreliable. Better: make every crash leave a full
memory dump. `fatal_exception` (`src/probe.c:120-178`) prints a report and calls `TerminateProcess` from inside the
first-chance handler, so Windows Error Reporting never sees it and no dump is written. Proposal (lab change, the
user to approve): write a minidump (`MiniDumpWriteDump`, full memory) from `fatal_exception` before terminating, into
`user\crashdumps\`. Then any random crash can be opened in WinDbg with the PDB, including the recorded draw's
captured state. Possible upstream PR: upstream 1.3.2 added crash reports; a dump would complement them.

**Done 2026-10-18 (approved by the user), lab change L1** (`src/probe.c`, uncommitted on `lab`):
`write_crash_dump()` called from `fatal_exception` after the report, before `TerminateProcess`. `dbghelp.dll` loaded
at run time (no link change, same pattern as `GetThreadDescription`); dir `<--user dir>\crashdumps` set in `main`;
`GOW3_CRASH_DUMP=0` off, `=full` adds all memory; default = private read-write memory (host heaps / stacks, where
recorded commands live) + data segments, handles, thread info, memory map, indirectly referenced memory; the guest's
mapped section stays out. Verified: injected `rip=0` under `cdb` after the runtime's handler was installed →
runtime report `Fault: execute access to 0000000000000000` + `Crash dump: ...\crashdumps\medievil-20261018-025025-41252.dmp`
(193 MB at that early point; in game it will be larger, size to note on the first real crash) → exit code 3 → the dump
opens in cdb, `.ecxr` gives the faulting context. Built clean (no new warnings). Draft PR record:
[pr-crash-dump.md](../pr-crash-dump.md).

**Lab change L2** (`vk_scheduler.cpp`, diagnostic only, not for upstream as is): `gow3:VkRecorder` is now sampled by
`GOW3_SAMPLE_FILE` too (`Gow3Sampler::SampleCurrentThread("VkRecorder")`); before, only `GpuCmd` (stage A) and
`DrawRec` (stage B) were. The game's own threads are not covered by it: use Windows Performance Recorder for them.
