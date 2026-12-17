---
id: graveyard-static-jitter
kind: issue
title: "Persistent frame-time jitter in views that were flat (static Graveyard view: 0.1% lows ~230 -> ~180-195)"
state: in progress
priority: high
order: 0
opened: 2026-12-12
updated: 2026-12-16
aliases:
  - jitter regression
  - static view jitter
cards:
  - "[[particle-single-fixed]]"
  - "[[single-particle-pass]]"
  - "[[eager-reads]]"
  - "[[separate-mips]]"
  - "[[disjoint-uploads]]"
  - "[[pipeline-warmup]]"
  - "[[hzb-remap]]"
  - "[[queue-priority]]"
  - "[[dt-bank]]"
---
## Now (2026-12-16)

In the user's current setup the view holds the cap in the 0.1% lows again (the user, 2026-12-16, dev build: "almost
always holding the cap in the .1% lows except when new shaders were being cached"). What that setup is, against the
shipped defaults: `frames_queued=2` (the largest single difference, the user's switch test), `GOW3_STAGE_B_CORE=1`,
`GOW3_UPLOAD_HASH=1`, and the three pool-churn fixes (`GOW3_SLATE_VERTICES=100`, `GOW3_TEMP_POOL_KEEP=1`,
`GOW3_HEIGHTFIELD_STRIDE=1`); the user-mode pause ([[signal-pause]]) is on by default.

Mechanism as measured: the GPU needs about 4.14 ms of a 4.22 ms frame here, stage B has little slack, the whole frame
is submitted at the flip, and at one frame queued the two are locked together, so any lateness of stage B (core
sharing, interrupts on its core, the upload episodes) becomes GPU idle. Not established: what changed on the machine
between 2026-12-06 and 2026-12-11 (the same 2.5.2 binary was flat before and jitters after; the one OS change in that
window is the security update KB5135566).

Nothing of this is a default yet. The follow-ups have their own records: [pool-churn-source](pool-churn-source.md),
[frames-queued-default](frames-queued-default.md), [upload-hash-followups](upload-hash-followups.md),
[startup-device-lost](startup-device-lost.md). Also open from this work: the split submission ([[submit-split]],
off in the user's setup; next step "submit when the GPU is about to run dry"), the dedicated core without the
priority raise ([[stage-b-core]]; the user saw one or two larger stutters with it), and r.GTSyncType=2 with flip
sync stutters badly (the user, 2026-12-14; card flip-sync not yet updated).

## Log from 2026-12-13 (the earlier "Now", with dated entries to 2026-12-16)

The static Graveyard view the user tests most (4K, DLSS 75%, 237 FPS cap, RTX 4090, GPU at ~100%) held 0.1% lows
near 230 until about 2026-12-11; since then a persistent jitter of frames just over the cap (RTSS 2026-12-13 08:32:
234 cur, 221.9 avg, 1% low 202.5, 0.1% low 192.6; the frame-time graph a dense row of small spikes). It is on every
map, in places that were flat, and in every pacing mode (the user). With shadow_resolution=dynamic it is a transient
(the user): facing the heavy view brings it for ~10-20 s, then the line goes flat apart from an occasional blip; slow
camera moves, NPCs moving or effects changing bring it back. With shadow_resolution=1024 (more shadow work, constant)
it never goes away (the user, 12:00 run).

The defect is the swing, not the load (the user): "Even if the load on the GPU is pushed beyond what it can hold on
the cap, it shouldn't swing wildly like it does ... Previously, not that long ago, the FPS would just sit lower
instead of jumping up and down by 30-50 FPS." In the 12:00 run the work per game frame is constant and the slow
presents are single frames between frames at the cap (Evidence).

Present with the release exes of faa5eb8 (built 2026-12-11 22:27) and 07038ba (2026-12-11 02:49); not with the
2.5.0 release (the user, three runs). Cause open. The user's leads: a change in the render pipeline (barriers,
drains, transfers, shader cache warm-up / streaming, readbacks, occlusion); the DeltaTime bank ([[dt-bank]],
[[deltatime-bank-vrr]]), on by default since 2026-12-06 (ef6c374), code unchanged since.

Found (2026-12-13 15:35 run, Evidence): in the jitter the GPU runs dry at the frame boundary. Stage B submits a
whole frame at the flip (2 submissions, both within ~1 ms after `irq`), after waiting for the VkRecorder thread to
finish the frame (`PrepareFrame` -> `CommandBuffer()` -> `SyncRecording`, median 456 us, p90 857 us), then waits for
the GPU to finish the previous frame (`frames_queued` = 1). When stage B + the recorder take longer than the GPU's
frame, the GPU idles until the next submission (gaps end ~20 us after it): those frames are the slow ones. The
2.5.2 pre-release shows the jitter too (the user, 12:45 run), although the user knows of testing with it and later
builds in this area without it: what tipped the balance (CPU side slower, GPU side faster, or the system) is open.

Baseline on record (plan-gpu-profiling.md, this spot, 2026-12-05 / 06): release with Reflex 4.37 ms median, p99
4.66, max 4.91 (229 FPS, evenly lower), no GPU gaps (0.004 ms idle in the slowest 1 %), staged uploads 2.78 MB a
frame "steady over 80 s", 104,500 BAR1 writes a frame. Today's flat phases match it (uploads ~2.8 MB, ~106,000 BAR1
writes). So the regression, stated in measured terms: episodes in which the buffer cache uploads 1.5-2.7x as much
per frame (4-7.7 MB), stage B falls behind and the GPU runs dry at the frame boundary (the 15:35 finding above; the
whole-frame submission and frames_queued = 1 were the same on 12-05, so they pass an overload on as a swing but are
not what changed).

Measured in those episodes (2026-12-13 17:45-18:12, Evidence): ~1.5-2.7x the write-protected page marks and
protection work at the same draws; one game thread with 19x the page-fault time, faulting in game code at guest
0x23c21b6-0x23c2249 (a loop storing two 80-byte records per step); in the 18:11 run the game's per-frame writes
are a ring of ~17-18 MB rewritten every ~6 frames (~2.7 MB a frame) that moves through memory over minutes
(0x2047 / 0x204b -> 0x206a / 0x206c -> 0x2012 / 0x201f), with ~1,020 page marks a frame while it sat at
0x206a / 0x206c (250-272 s, jitter; but 274-282 s there was flat at ~690) against ~685 elsewhere. CPU clocks, IPC,
QoS, paging, disk, memory compression, VRAM placement, PCIe link, other processes and the cost of a fault on this PC
are ruled out as differences (Evidence).

Not established (overturned 2026-12-13, the user's screenshots and review): that the writer is a "beam / trail
effect" active only in the jitter (the trail is on screen in flat phases too; the capture shows where that code
faults, not when it writes); that former shadow-map memory matters; any role of the save file or the game state;
that the 2.5.2 run (once, fresh cache folder, today's settings) clears the code. Open: which binding makes the
buffer cache upload the extra data, whether those bytes changed, and why 2.5.2 shows it now.

Found (2026-12-13 19:12-21:01, release faa5eb8 unless said; Evidence has the numbers):
- Uploads (dev run 19:12, `-uploads.csv`): steady ~2.8 MB a frame, all large ones from the vertex-buffer binding
  (`vk_rasterizer.cpp:2362`), 95-98% of sampled pages byte-identical to their previous upload. Redundant, but
  already 2.78 MB on 12-05, so not shown to be the regression. Per game frame, uploads and page marks are the same
  in slow and normal frames (corr +0.04): they set the level, not the swing.
- Stage B does the same instructions in jitter and flat (30.6 M vs 30.2 M a frame, capture 3 of 17:48); it runs
  slower when it shares its physical core. (a) The graphics interrupts (~145 ms of interrupt + DPC work a second)
  land on CPU 0: frames with stage B on CPU 0 are >= 4.8 ms 46-47% of the time against 3-5% elsewhere; in capture 3
  stage B's share of CPU 0 goes 42% -> 24% -> 1% as the jitter fades. (b) Its SMT sibling: 8.80 M instructions/ms
  with the sibling idle, 5.20 M with it busy (-41%), same curve in three captures; the sibling is busy 22% of stage
  B's run time in short frames, 50-59% in long ones; two thirds of that is the pipeline's own threads, the rest the
  idle-priority draw-preparation helpers (bursts of 9-14 game threads running).
- Affinity without CPU 0 / 1 (the user, 20:17 captures): interrupts stay on CPU 0, none land under stage B, frames
  >= 4.8 ms 13.4% -> 6.6%; jitter still there (the user).
- `GOW3_STAGE_B_CORE=1` (card stage-b-core; 20:44 and 20:56 runs): "improved, not eliminated" (the user); stage B's
  run time is then steady (3.37-3.74 ms, IPC 1.90-1.81, sibling idle 94%), 0.1% lows ~195-200 (the user). In the
  21:01 capture the GPU's main queue executes for 100% of every frame (no idle), and the remaining slow frames are
  the GPU taking longer for the same frame (4.82 against 4.23 ms; 27 of 2,349 frames over 4.7 ms); stage B's extra
  time in them is one kernel wait a frame that starts 0.07 ms after the flip and is ended from an interrupt (the
  wait for the GPU): 0.71 ms in short frames, ~1.0 ms in long ones.
- Dev run 21:44 (92ecae3, switch off, `GOW3_SECTIONS=1`, stage B parts per game frame; diagnostics inflate stage B
  to ~3.9 ms): the user saw 0.1% lows of ~160, then ~230, then sporadic jitter, with no input. Arrival (69-78 s):
  uploads 5-7.3 MB a frame, stage B 4.3-4.5 ms busy, ~60 us idle. After it, 3 s blocks alternate between flat
  (stage B 3.86 ms busy) and sporadic (4.06 ms) with identical counts (per-pass draws, 36 submits, 247 pass ends,
  2.77 MB uploads, 12 protect calls): +140 us of the +200 is the wait for a GPU tick at the flip
  (`wait_gpu_ticks_us` 144 -> 284, `Scheduler::Wait`, the frames-ahead limit), +50 us draws; the wait for the
  recorder at the flip is 1-2 us, the WRITE_DATA wait 52 -> 58 us. Per game frame, long frames have every draw
  part 30-40% slower at the same per-pass draws (core sharing, above). Non-draw work on stage B is 450-600 us a
  frame (flip 235-370, submit 86, end of pipe 58, WRITE_DATA 52, end of shader 7; DMA, occlusion, readback
  waits 0).
- Nsight light captures 22:04 / 22:06 (dev 92ecae3 without stats, switch off, `nsysl-gy-phases-1/2`, 9 s and 30 s,
  flat and jittery 2 s blocks in both): the GPU's work per frame is constant (SMs active 3.14 ms, SM issue 1.32 ms,
  pixel 0.755 ms, the same in every block and in frames up to 4.9 ms); the engine is busy ~4.14 ms a frame against
  the 4.22 ms cap. What grows with the presented frame's length is engine idle: 0.08 ms (frames under 4.3 ms),
  0.32 (4.3-4.6), 0.57 (4.6-4.9), 0.76 (4.9-5.3), 1.09 (over 5.3); busy time only rises above 4.9 ms (+0.1-0.3).
  1,541 idle gaps of >= 150 us in 30 s (median 450 us, 26.8 ms/s): 77% start before stage B reaches the flip
  (median 303 us before, p10 843), all end ~23 us after a draw submission, 100-300 us after the flip; a gap starts
  4.17 ms after the previous frame's submission. So in the slow frames the GPU has finished the previous frame and
  waits for the next one, which stage B submits whole at the flip: stage B's lateness becomes GPU idle one for one,
  with ~80 us of GPU headroom a frame to win it back. Flat and jittery blocks differ in idle (0.09 against 0.16 ms
  a frame), not in GPU work. (Corrects the 21:44 reading that the GPU finishes later in the sporadic blocks.)
- Wait and readback report (dev 92ecae3, `GOW3_PERF_DIAG=1`, 5 s reports, 22:21 run; timing perturbed, used as an
  inventory; 1,168 frames a report): the only GPU wait with time in it is the frames-ahead wait
  (`vk_presenter.cpp:834`, once a frame, 0.29-0.31 ms on average, max 1.0-1.7 ms); `buffer.cpp:287` 2.1 calls a
  frame, 0 ms. Host copy waits: the WRITE_DATA one (`liverpool.cpp:2466`), 0.9 a frame, ~10 us. Readbacks: 2 queued
  a frame (one 256x256, two 1x1 on alternate frames), no demand waits, no CPU access while pending. Buffer
  downloads that wait for the GPU: none; ~10 write-fault downloads a second on one 64 KiB page, twinned. Submission
  lock: no waits. Pass ends per frame ~248: 179 target switches, 61 `FlushBarriers`, 4 compute dispatches, 1.8
  `CopyBuffer`, 4 others; passes reopened on the same targets ~2.1 a frame (1.1 after a buffer upload copy, 1.0
  after a compute barrier). So the upload copies cost about one avoidable pass break a frame, not one per copy.
- 2026-12-13 / 14, what changed on the PC. The user: 2.5.2 downloaded from GitHub jitters in this view today and
  was flat on 12-06, so it is not our code. Update history (event log): 26300.10075 since 12-04 (flat on 12-06),
  KB5135566 (26300.10248, the December security update: new `ntoskrnl.exe` / `hvax64.exe`) at the 12-11 10:32
  reboot, KB5143899 (.10253) on 12-12. Unchanged: microcode (BIOS revision), BIOS, memory at 6000, NVIDIA 616.92,
  the graphics interrupts (12-06 capture: 1,449/s, 38 ms/s, CPU 0, as today), Defender's CPU use, view_distance = 1.
  The hypervisor and VBS run (Credential Guard; memory integrity off), as before. Research report
  (`C:\Users\Ty\MediEvil\reports\Windows December update game jitter.md`): Microsoft documents no scheduler,
  memory or gaming change; the update carries 54 Hyper-V and 34 kernel fixes with no behaviour notes; no public
  stutter reports yet.
- Jitter against placement across 82 one-second blocks of the 17:48 capture: interrupt work landing under stage B
  correlates +0.64 with its late frames (18 us a frame in the flattest third, 70 us in the most jittery), stage A
  on that core -0.59; instructions per frame unchanged. 12-06 capture (`blips-graveyard`, view not recorded): stage
  B 68% and the recorder 69% of a core against 86-90% today; by module the game's own code +3-16%, our runtime
  +16-29%, the NVIDIA user-mode driver +35-41% (so not an even slowdown of all code).
- `GOW3_SUBMIT_SPLIT=50` (release fd0770a, 23:01, after a restart at 23:00): the user: no persistent jitter, random
  spikes every few seconds, sensitive to load. Steady stretch: 954 stage B frames over 4.6 ms, 105 presents over
  4.6 ms; a stage B frame of 4.6-4.8 ms is followed by a late present 3% of the time, 5.0-5.3 ms 19%, over
  5.8 ms 71%; 79% of the presents over 5.0 ms follow a stage B frame of 4.8 ms or more.
- membench (`research/tools/membench`, 2026-12-14, hypervisor on): protection and fault costs are the same in
  private memory, a plain section and the runtime's layout (VirtualProtect 0.36 us for 1 page, 0.02 us a page for
  1,024; fault round trip 2.2 us); other threads lose under 2% against the pattern at 237 frames a second. After a
  fault opens a 64-page window, the first write to each other page still enters the kernel (31 us a window,
  ~0.48 us a page): one frame of the pattern (1,408 pages) costs the writing thread ~0.72 ms. No baseline from
  before the update for these numbers.
- `GOW3_SIGNAL_PAUSE_US` default (200 us) with the split on (release 206e4e9, 00:36 run): the user: "appears to be
  an improvement". Steady stretch 70-150 s against the 23:01 run's 120-245 s: stage B frames over 4.6 ms 0-2.8%
  of each 10 s block (was 2.2-5.8%), presents over 5.0 ms 0-0.13% (was 0-0.51%), 0.1% lows 201-232 (was 180-229).
  One run each, views not timed, so a tendency, not a measurement of the patch alone.
- Write tracking by source (dev f411d2f, 01:17 run, `GOW3_HOT_PROBE=1`, steady heavy view, per frame): 1.0
  write-fault exception, ~10 pages opened by its window; 683 protected pages marked by ranges in 4.7 unprotect
  calls (~145 pages, ~580 KiB each); 9.8 protect calls over 1,396 pages; 2.78 MB uploaded. The ranges are guest
  unmaps: UE4 decommits pool memory every frame (`Rasterizer::UnmapMemory` -> `ReadMemory`'s unmap branch marks the
  range CPU-modified, comment there). The level-select menu (53 draws) already has 490 pages and 2.0 MB a frame.
  Hot probe: pages marked 3 times or more grow to 80,381 (314 MB) in 150 s, and binds cover 22,900 of them a
  frame (750 binds). So "keep constantly rewritten pages writable and compare / re-upload on bind" is not viable
  here (33 times today's upload volume): the pages are not rewritten in place, the allocator cycles through a large
  area. This overturns the design proposed on 2026-12-14 (change A).
- Design history for the pool churn: M1 (pool views kept across a decommit, 2026-10-18) and decommit-keep-access
  (`perf_cheap_frees`, default since 2026-10-21) already make the guest's decommit a bookkeeping step with no host
  protection change; UE4 decommits and recommits the same pages 5-6 times a frame (~1,100 a second, T-M1 table
  stats). What is left per frame: the recommit's `VirtualProtect`, the tracker's unprotect at the unmap mark (4.7
  calls) and stage B's protect after the upload (9.8 calls, ~82 us).
- Overturned (2026-12-14): "the game thread enters the kernel once per page on its first write (~0.33 ms a
  frame)". membench shows that cost for its own protect / write pattern, but Windows' counter for the game
  (17:01 run, `\Process\Page Faults/sec`, 198 s) reads 2-600 faults a second in steady play, jittery or flat
  (correlation with the late-frame share -0.06), with rare bursts (11,000, 164,000, 424,000 while loading). So the
  game does not take per-page faults in steady state, and page faults do not track the jitter.
- `GOW3_UPLOAD_HASH=1` (card upload-hash): fix built 2026-12-14 18:44 (release and dev), not run. A CPU-marked
  page whose guest bytes hash as the bytes last uploaded is not uploaded again; aimed at the 2.7 MB a frame of
  unchanged uploads the pool churn causes. On for the next run through `extra-env.txt`, with the split.
- Run conditions to keep in mind when comparing: the DeltaTime bank is off in every run from 2026-12-13 17:37 on
  (the user: it hides the underlying behaviour); the runs before that on 12-13 had it on (mode 2, mode 1 at
  11:11). HZB occlusion off (the user, 2026-12-14 evening, release): the heavy view holds the same frame rate and
  0.1% lows once the jitter has passed; in the 20:51 dev run HZB hid 62-124 of 510-640 tested objects a frame
  there (a hilltop: little is hidden), so its saving is small in this view.
- Not this issue, found while the user tested the Deck switches (2026-12-14 21:27-21:47, release ff81330): 5 of 14
  launches stopped 7-9 s into start-up with "vk_scheduler.cpp:1145 SubmitExecution: Assertion Failed! Device lost
  during submit", right after the HDR swapchain line, exit code 23. It hit every switch set tried, twice with all
  seven on; the one launch with early_frame_eop off that got past start-up ran 1 min 12 s and exited normally
  (21:41:54), as did one with early_frame_eop and decode_pacing both off (21:39:58). The same stop is in the logs
  of 12-01 02:13, 12-02 02:37 and 12-13 11:12 (8-9 s in each). So early_frame_eop off does not crash the game; an
  intermittent start-up device loss does, more often tonight (quick relaunches, or the new build: not known). It
  has no issue record of its own yet.
- The user's frame-sync runs (2026-12-14 22:31-23:01, release ff81330, no flip traces: `present_frame_trace=0`):
  `r.GTSyncType=2` (with `GOW3_FLIP_SYNC=1`, slack 2 and 4): "some bad stutters". `r.GTSyncType=1`: "appears to
  help a lot", best with `rhi.SyncSlackMS=6` (the user; the frame-sync study has the slack read only by mode 2's
  flip-offset code, so an effect under mode 1 is not expected and not checked). Other settings changed across
  those runs too: `GOW3_SUBMIT_SPLIT` 0 / 25 / 50, flip sync on and off, display lock, and at the end
  `frames_queued=2` and `perf_dt_bank=1` in the ini. Early frame EOP off could not be judged (start-up stops).
  A pair with the trace on and one change is still to do.
- 2026-12-15: two release runs (16:24, 16:28) with identical settings (GTSyncType 1 on in both: the "off" run was
  not off), `frames_queued=2`, upload hash on, split off, bank off: steady blocks at 0.23% / 0.24% of presents over
  4.6 ms, 0.1% low 203 / 202 (most 10 s blocks 223-232), stage B frames over 4.6 ms 3.9% / 3.2%. The user then
  switched frames queued alone: at 1 the jitter is there, at 2 or unlimited "just an occasional blip". So the
  frames-ahead wait at the flip (stage B held to the GPU's finish of the previous frame) is what turns stage B's
  and the GPU's small variations into the swing in this view; 2 hides it at the cost of up to a frame of latency
  when the GPU is the limit. (0 / unlimited: card frames-queued-2 says never, 12.5 / 25 ms alternation at 80 FPS.)
- 2026-12-15, the user's working configuration on the PC (release ff81330): frames queued 2, `GOW3_UPLOAD_HASH=1`,
  `GOW3_STAGE_B_CORE=1`, split off, GTSyncType 1 line still active, bank off. Played the Graveyard and Cemetery Hill:
  with the dedicated core the blips were "reduced for sure", with "one or two extra high amplitude stutters in
  gameplay" the user does not think exist with it off (the October rejection's symptom, milder). The user: these
  settings are the best on this system. Not defaults: each is a mask or a prototype.
- Checkpoint (the user, 2026-12-15): the working state is marked known good. Code gpu-profiling ff81330, local tag
  `checkpoint-20261215-known-good`; the exes (release 12-14 20:49, dev 20:50), `medievil.ini`, `extra-env.txt` and
  the launcher's settings are copied to `C:\Users\Ty\MediEvil\baselines\checkpoint-20261215-ff81330`. Settings:
  frames queued 2, `GOW3_UPLOAD_HASH=1`, `GOW3_STAGE_B_CORE=1`, `GOW3_SUBMIT_SPLIT=0`, bank off, Reflex at 237, HZB
  occlusion on.
- Next (the user's choice): stop the pool commit / decommit churn at its source in the game ("level 2"), on branch
  `pool-churn-source` from ff81330. Start: static analysis of the two allocator functions the pool caller table
  named (commit returns to guest+0x8f812d, decommit to guest+0x8f890f < guest+0x8f85a7); outputs in
  `research-data\ghidra\pool`.
- Static analysis of the 01.02 eboot (2026-12-15, `research-data\ghidra\pool`; the old Ghidra project is 01.00, a
  new one `pool\proj` holds 01.02; function names are the analyst's): the PS4 layer's region allocator (CPU
  0x1000000000 8 GiB, GPU Garlic 0x2000000000 8 GiB, GPU Onion 0x3000000000 1 GiB) commits in 0x8f7f00 (call at
  0x8f8128) and decommits in 0x8f8790 (call at 0x8f890a) with no condition but the region type. On top, the Gnm
  RHI's GPU block allocator (allocate 0x8e4440, free 0x8e4530, process frees 0x8e4680): blocks of 32 KiB or less
  come from 64 KiB chunks that are never released; larger ones are committed on allocation and, once freed, are
  decommitted at the next frame end after the GPU passed the frame they were freed in. No cache, no threshold, no
  console variable on that path. Lowest free address is reused first. Likely source of the churn [inferred, not
  counted]: write-locks of vertex / index / structured buffers (0x687a40 and the create-and-lock slots 0x6906c0 /
  0x690ca0), which allocate a new block of the buffer's full size and free the old one on every lock. So the game
  does rewrite that data every frame; removing the decommit alone would turn range marks into writes on tracked
  pages, not remove the uploads. Patch candidates on record there (not applied): skip the kernel release for
  Garlic (5 bytes at 0x8f88aa) or for all pools (5 bytes at 0x8f890a), or the same in the runtime; each needs a
  commit of an already committed range to succeed.
- 2026-12-15 17:33 dev run (pool-churn-source f3015fd, pool caller table, 147 s: menu, map, Graveyard; table full at
  768 chains, 105,203 calls not counted, so totals are lower bounds). Measured, commits by the RHI function that
  allocated: buffer write-lock (return 0x687a8e) 23,807 calls / 44,643 MiB, 44,370 MiB of it from one caller
  guest+0x194a5f3, about one per frame; temp-block pool (0x697ca0) 4,651 calls / 14,100 MiB, mostly 8 MiB blocks;
  22,600 calls of 256 KiB with the caller cut off; engine malloc 2,592 MiB; surface memory about 1,750 MiB.
  Decommits: 153,292 calls from the frame-end free processing.
- 2026-12-15 static analysis of the 01.02 image (outputs research-data/ghidra/pool/dec-7..9.txt). Code shows:
  guest+0x194a5f3 is the Slate (UI) vertex and index buffer update command (0x194a5b0, queued by 0x1939cc0 =
  FSlateRHIRenderingPolicy::UpdateVertexAndIndexBuffers); it write-locks the vertex buffer (count x 40 bytes) and
  the index buffer (count x 4) once per Slate draw with any geometry. The shared lock 0x687a40 ignores the
  requested size and allocates a new block of the buffer's full size (0x687a78) on every lock. The buffer is
  grow-only, minimum from `[SlateRenderer] NumPreallocatedVertices` (clamped 100..1,000,000).
  Measured from the game's paks: `Engine/Config/BaseEngine.ini` sets NumPreallocatedVertices=50000, i.e. 2,000,000
  bytes of vertices and 200,000 bytes of indices (256 KiB block): both match the run's sizes. Inferred (counts and
  sizes, no stack proof): the 256 KiB commits are the same command's index lock.
  Temp-block pool: blocks are freed when idle for more than 5 frames (three `cmp edx,6` in 0x68b360).
  Patch ideas not applied: lower NumPreallocatedVertices through the override pak; temp-pool idle threshold 6 -> 127
  (bytes at 0x68b431, 0x68b4d1, 0x68b578); lock allocating only the locked range (0x687a78, medium risk); Slate-only
  in-place lock (unsafe while stage B lags the game).
- 2026-12-15 17:57 dev run with GOW3_SLATE_VERTICES=100 (card slate-prealloc): the per-frame UI buffer commits fell
  from 1.92 MiB + 256 KiB to 64 KiB; bytes to check per frame 2,000 -> 43 KiB in the menu and about 2,750 -> 900 KiB
  in the Graveyard; range marks 680 -> 210 pages a frame. Not a pacing measurement (dev build, views not matched).
- 2026-12-15 18:38 dev run with GOW3_TEMP_POOL_KEEP=1 added (card temp-pool-keep): temp-pool commits 47 -> 3.3 a
  second; heavy view held 10 minutes with 0.0-0.3% of stage B frames over 4.6 ms. The UI buffer grew during the
  session (lock blocks averaging 314 KiB): the slate-prealloc gain shrinks after a heavy UI screen.
- Checkpoint 2026-12-15, second (the user: a good state): code `pool-churn-source` 6789bcb, local tag
  `checkpoint-20261215-pool-churn`; exes (release 12-14 20:49 = ff81330, dev 12-15 17:28), `medievil.ini`,
  `extra-env.txt` and the launcher's settings copied to `C:\Users\Ty\MediEvil\baselines\checkpoint-20261215-6789bcb`.
  On top of the first checkpoint: `GOW3_SLATE_VERTICES=100` (card slate-prealloc) and `GOW3_TEMP_POOL_KEEP=1`
  (card temp-pool-keep), both script / patch-file changes, no exe change. Tested by the user in dev runs only
  (17:57, 18:38); known: the UI buffer grows with the heaviest menu shown.
- 2026-12-15 23:08: GOW3_LOCK_RANGE=1 (card lock-range) rejected: a screen-filling wrong triangle and flicker in the
  main menu, two upload hash audit mismatches. Patch removed; extra-env.txt back to the second checkpoint's.
- 2026-12-16 static analysis of the remaining write-lock commits (owner table of the 23:26 dev run; outputs
  research-data/ghidra/pool/dec-10.txt, dec-11.txt):
  - guest+0xfb13d0 (about 250 commits a second, average 277 KiB, up to 1,664 KiB) is in 0xfb1190 =
    FGlobalDynamicVertexBuffer::Allocate: each pool buffer is locked whole on its first use per frame. Users found:
    the occlusion query batcher (0x1536910) and particle emitter rendering (inferred). Real per-frame data.
  - guest+0xfb1b2b (64 KiB commits) is in 0xfb18c0 = FGlobalDynamicIndexBuffer::Allocate, caller 0x23ad5f0
    (trail / beam emitters, inferred). Real per-frame data. A 32 KiB pool granularity patch is possible (6 writes),
    not built.
  - guest+0x11befc1 (about 86 commits a second, each 256 KiB) is in 0x11be9e0 = UploadHeightfieldDescriptions
    (distance-field passes; landscape component descriptions, 10 vectors of 16 bytes a component). Code read by
    Claude too: the buffer (resource g+0x5b67e68) is created with stride x capacity x 16 bytes (0x117be00), but
    capacity already counts vectors (the array's Num x 5 / 4, 0x11bef50-0x11bef73), and stride is 10 (initialiser
    0x1203bd8: movabs rax, 0xa00000001), so the buffer is ten times what is written (Num x 16 bytes, 0x11befc1).
    It is locked whole and rewritten every time such a pass runs, with no change check. Patch idea, not built:
    the byte at 0x1203bde 0a -> 01 (buffer = capacity x 16 bytes, about 26 KiB here: under the allocator's 32 KiB
    keep limit).
  - guest+0x687c62, 0x680780, 0x687abd in the owner table are stale stack values, not callers.
- 2026-12-16 01:18 dev run with GOW3_HEIGHTFIELD_STRIDE=1 (card heightfield-stride; 17 min, three levels): the
  256 KiB landscape buffer commits are gone, audit 386,943 equal / 0 different, no issue seen by the user.
  Largest write-lock owners left in that run: guest+0x10dd4b7 (130,074 commits of 1,024 KiB, not identified),
  guest+0xfb13d0 (global dynamic vertex pool, 255,771 commits, average 254 KiB), guest+0x194a5f3 (Slate, 234,278
  of 64 KiB), guest+0xfb1b2b (global dynamic index pool, 145,206 of 64 KiB).
- 2026-12-16 static analysis of the 1,024 KiB write-lock commits (outputs research-data/ghidra/pool/dec-12.txt,
  dec-13.txt; not re-read by Claude): guest+0x10dd4b7 is a stale stack value (return address inside the
  set-render-targets helper 0x10dd370), not the caller. Every 1,024 KiB commit fits one buffer: the GPU particle
  simulation's scratch vertex buffer (resource g+0x5c16908, size global g+0x5c16840 = max(0x10000, 512 x 512 x 4),
  set in the static initialiser at 0x23cf6d6, a compile-time constant). Users, each locking it whole when it has
  work: the simulation step 0x23658c0 (tiles x 8 bytes), two inject functions 0x236c6f0 / 0x236d330 (new
  particles x 72), and 0x233f9a0 (sum x 4, no cap against the buffer size, not identified). The data is real
  per-frame data, a few hundred bytes to a few KiB in a 1 MiB block. No console variable or ini value. A patch to
  32 KiB exists on paper (0x23cf6d9, 0x23cf6e6) and is NOT safe as it stands: 0x233f9a0 would write past the
  buffer above 8,192 entries. Which user owns the 130,074 commits: not determined (the lock's real return address
  is 0x80 bytes above the stack slot holding 0x687a8e; the owner table does not read it yet).
- 2026-12-16 23:09 release run with the new defaults and nothing in extra-env.txt (exe 22:15, source 8a86913; 15 min
  42 s, the frame trace on; 61 patch writes, both new patches applied, no periodic log line, exit 0). The user: "the
  results are fairly good, certainly compared to the jitter that existed before. I think we clawed back all the
  performance lost from the windows update, and more." Trace (which views is not recorded):
  - 30-260 s, at the 237 cap: per 10 s block the 0.1% low has median 232 (223-225 in the two release runs of
    2026-12-15 16:24 / 16:28, the tuned setup before the source fixes), 1% low 232 (226-228), presents over 4.6 ms
    0.16% (0.22-0.24%); one 673 ms hitch inside the window.
  - 500-800 s, a view the GPU limits to 226 FPS: 0.1% low 214 in every block (210-216), 1 present over 5.0 ms in
    286 s, frame time sd 0.040 ms: it sits lower without swinging, at frames queued 2.
- Not established: why core sharing costs more than on 12-05 (Windows updates KB5137299 / KB5143899 changed in
  between; thread placement is a candidate, unproven); what makes the GPU take 0.3-0.9 ms longer for some frames.
  On record against core sharing: T-HZ4h (October) rejected the same switch for worse stutters.

Next: propose the redundant-upload fix (skip uploading pages whose bytes match the last upload; cards S2,
gpu-write-twins, D2, hot-pages) and a core placement for stage B without the priority raise; then per-range GPU
timing (Nsight) for the frames the GPU takes longer on. Old flip traces and run logs are not used for conclusions:
they lack the spot and what the user was testing (the user, 2026-12-13); the gpu-profiling plan's runs are used
because their spot and setup were written down at the time.

## Ruled out (and how far)

- The three newest barrier changes, all off at once (`GOW3_EAGER_READS=0`, `GOW3_SEPARATE_MIPS=0`,
  `GOW3_DISJOINT_UPLOADS=0`; 2026-12-12 07:24 run, 100% TAA, which the user says costs the GPU about what DLSS 75%
  does): jitter still there. Also the 07038ba exe has none of them.
- View distance: the user changed it 1 -> 2 -> 1; jitter at 1.
- HDR off, and the DXGI low-priority present ("Steadier frames through DXGI") off (the user, 2026-12-12): no change.
- Driver and OS: NVIDIA 616.92 and Windows 10.0.26300 unchanged since 2026-11-27 (run logs); the user's 2.5.0 runs
  on them have no jitter.
- In the 2026-12-12 07:53 WPR capture (4 s, 07038ba exe): no GPU idle waiting for our submissions or for semaphores,
  no video memory paging, the three other GPU queues of ours unchanged between normal and slow frames.
- The 1/30 particle fixed-step patch (removed by 07038ba): put back for the 2026-12-13 11:12 run (62 writes,
  `GOW3_PARTICLE_SINGLE_FIXED=1`, current release exe): jitter still there (the user).
- Pacing: Reflex vs precise limiter, VSync on / off, pipeline binary cache off, "prepare saved shaders" off (the
  user, 2026-12-13): jitter in every combination.
- Dynamic shadow resolution: at shadow_resolution=1024 the shadow work per frame is constant (258.6 shadow-depth
  draws every game frame) and the jitter stays (12:00 run).

## Evidence

- WPR `D:\MediEvil-archive\research-data\wpr\Graveyard-Jitter-DLSS-75-20261212-075334.etl` with flip trace
  `flip-trace-20261212-074514.csv` (07038ba exe), ETW 233.6-237.4 s: the game's main GPU hardware queue is executing
  100% of the time in normal and slow frames; slow frames (> 4.7 ms, 56 of 704) carry ~0.6 ms more GPU execution
  (4.87 vs 4.25 ms). Stage A / B and the recorder finish within the frame, scheduling delays <= 0.15 ms. The user
  (2026-12-13): not convinced the cause is not on the CPU / pipeline side; one 4 s window is not enough. Scripts:
  `research/tools/etw_gpu_queue_frames.py`, `etw_gpu_paging_frames.py` (code repo).
- 2026-12-13 11:47 dev run, shadow_resolution=dynamic (`frame-stats-20261213-114743*.csv` and the flip trace of the
  same time; script `jitter_windows.py`, session scratchpad): 2 s windows split into jittery (> 5 % of frames over
  4.6 ms) and flat in the same view. Per frame, jittery vs flat: shadow-depth draws 92.5 vs 42.5 (p99 313 vs 86),
  stage B time on shadow depth 225 vs 51 us, scene colour 362 vs 183 us, new images 1.4 vs 0, buffer uploads 5.0 vs
  2.6 MB, pages put under protection 3,284 vs 1,346, stage B waiting for the GPU 501 vs 202 us. A correlation in that
  run (more work in the jittery windows), not a cause: in the 12:00 run the work is constant and the jitter stays.
- 2026-12-13 12:00 dev run, shadow_resolution=1024, Reflex 237, 4K DLSS 75%, the user facing the heavy view
  (`flip-trace-20261213-120026.csv`, `frame-stats-20261213-120026{,-stageb,-hzb}.csv`; scripts `osc_*.py`, session
  scratchpad), 72-212 s:
  - Work per game frame (stage B table; its rows match the flip trace's `irq` within ~1 us): ~1,828 draws in every
    frame, every render-target class flat (shadow depth 258.6), slow and normal presents alike. The frame-stats rows
    are cut at the present, so a longer interval holds more work there; per-frame questions use the stage B table.
  - Presents: 4.40 ms on average (~227 FPS); 52 % at the cap (<= 4.3 ms), 15 % over 4.6 ms. Slow presents are
    single frames (4,282 of ~4,560 runs of slow presents are one frame long), 1-15 frames at the cap between them;
    lag-1 autocorrelation of the present interval -0.14. A per-frame FPS readout swings between 237 and ~190-205.
  - Stage B busy ~98 % of each frame (4.3 of 4.4 ms; busy includes its waits inside packets, GPU ticks ~0.4-0.5 ms a
    frame). Present preparation (`irq` -> `queued`: `PrepareFrame` / `GetRenderFrame`) p10 / median / p90 0.20 /
    0.59 / 0.85 ms; the present thread from `release` to `present_start` (acquire, blit submit, Reflex sleep) 1.28 /
    1.62 / 1.98 ms.
  - Averaged around a slow present, against the stretch's average: stage B's interval for that frame +0.18 ms (every
    pass 4-7 % longer), the present thread's `release` -> `present_start` +0.23 ms.
- 2026-12-13 12:45 run, 2.5.2 pre-release (published zip, SHA-256 checked), same settings and spot: from 68 s
  215-225 FPS, 20-35 % of frames over 4.6 ms: the jitter is there too.
- 2026-12-13 14:03 WPR JitterGpu (`gy-cpu-20261213-140457.etl`, release exe faa5eb8; steady jitter ETW 11.2-15.8 s,
  1,050 frames): main GPU queue executing 99.7 % (slow frames 4.82 of 4.89 ms); per frame, slow and normal frames
  have the same CPU picture (stage B / recorder / stage A run times, scheduling delays 0.02-0.1 ms, DPC + ISR
  0.65 ms). A separate stretch of 8-12 ms frames (88-93 s) had the GPU idle with nothing queued (1-3.7 ms) while the
  game frame / stage A stretched: not the steady jitter.
- 2026-12-13 14:36 Nsight Systems light (`nsysl-gy-jitter-1`, GPU metrics at 20 kHz; script `nsys_frames.py`,
  `nsys_samples.py`, `nsys_gaps.py`, session scratchpad): GPC clock flat (2.78-2.79 GHz). Jitter stretches, slow vs
  normal frames: graphics engine busy 4.75 vs 4.18 ms, idle 0.27 vs 0.06 ms (one gap of ~0.2-0.35 ms in about half
  of the slow frames, almost no PCIe traffic during it), busy with SM issue < 15 % 1.62 vs 1.41 ms, PCIe received
  +25 %, BAR1 writes +35 %. No other process's context on the GPU in any jitter frame (114-139 s: DWM composition
  after an alt-tab during the capture, excluded). 746 gaps >= 150 us in ~39 s; stage B on the CPU through 97 % of
  them; 26 % inside the present preparation (end at `queued`, +1 us median), 74 % before stage B reaches the flip
  (end 0.13 ms after `irq`).
- 2026-12-13 15:35 dev run, `GOW3_FLIP_TRACE_SUBMITS=1` (521fd14) + Nsight light (`nsysl-gy-submits-1`, 136-149 s:
  216.7 FPS, 35 % over 4.6 ms; script `nsys_submits.py`): draw submissions 2.00 a frame, 55 % within 0.2 ms after
  `irq`, 41 % 0.2-1 ms after, none earlier in the frame; 412 gaps >= 150 us (median 450 us): 282 end ~20 us (p90
  52 us) after a draw submission returned, 44 after a present submission; a gap starts 4.55 ms (p10-p90 4.41-4.64)
  after the previous draw submission. Present preparation: free-frame wait 1 us, fence wait 2 us, then 456 us
  (p90 857, p99 1,076) until `queued`: `CommandBuffer()` waits for the VkRecorder thread (`SyncRecording`), then
  the present copy is recorded.
- 2026-12-13 17:01 counters run (typeperf 1 Hz + nvidia-smi 4 Hz, `D:\MediEvil-archive\research-data\counters\
  gy-counters-20261213-170140-*`): jitter and flat phases alike: PCIe Gen 4 x16, VRAM 5.8-6.2 GB of 24, the game's
  non-local GPU memory 440 MB constant, GPU clock 2.9 GHz, no memory-compression CPU, no disk reads, game page faults
  tens to hundreds a second.
- 2026-12-13 17:45 run, WPR JitterPmc (`gy-pmc-20261213-174845.etl`, 12 s, nothing moved, no load inside: jitter
  194-197 s, flat 198-205 s; `etw_pmc_frames.py`, session scratchpad): per frame, stage B 31.4 vs 30.3 M
  instructions at IPC 1.61 vs 1.72 (cache misses 7.96 vs 7.06 per 1k), recorder IPC 0.92 vs 1.00, one game thread
  12.0 vs 8.8 M instructions; clocks 4.70-4.75 GHz and QoS Important in both. That game thread's kernel time 10 % vs
  2.3 % of wall time (KiPageFault 4.87 vs 0.26 %), its faulting code at guest 0x23c21b6-0x23c2249 (189 samples vs 0).
- 2026-12-13 18:11 dev run with the fault / image tables (afafb06; `frame-stats-20261213-181152-{faults,images}.csv`,
  `fault_regions.py`, `fault_diff.py`, session scratchpad): Graveyard 250-272 s 970-1,100 page marks a frame with
  9-18 % frames over 4.6 ms, 274-320 s ~685 mostly flat; the extra in 0x2068000000-0x2070000000 (730-890 a frame,
  then ~4 from 284 s); 2048x2048 D16 images registered / unregistered there (e.g. 0x206c800000: unregistered
  252.0 s, marks 252.0-272.7 s).
- 2026-12-13 fault benchmark (`faultbench.c`, session scratchpad; section view, VEH, VirtualProtect as the runtime):
  VirtualProtect 0.37 us a 1-page call (0.02-0.04 us a page in larger ranges), write-fault round trip 2.2 us, a
  448k faults/s storm left another thread's memory streaming unchanged (+0.1 %).

## Timeline

- 2026-12-06 .. 2026-12-11 02:41: runs with the 1/30 particle fixed-step patch (62 writes), the Graveyard view flat.
- 2026-12-11 02:49 07038ba: the patch removed (it drew the map's fog wedge).
- 2026-12-11 15:33-17:24 aafb01e, 28283cd, 2ca21cd, faa5eb8: separate mips, eager reads, disjoint uploads (all
  default on); release exe built 22:27.
- 2026-12-12 03:34 release run (faa5eb8 exe): lows ~230 in the Graveyard spot, "little blips here or there" (the user).
- 2026-12-12 ~07:00 the user: persistent jitter on every map, in places that were flat; 2.5.0 has none.
- 2026-12-12 07:24 run: the three switches off; jitter still there (100% TAA).
- 2026-12-12 07:45 run with the 07038ba release exe: jitter present; WPR capture 07:53 (Evidence).
- 2026-12-12 the map fog wedge is back as well, without the patch (card particle-single-fixed).
- 2026-12-13 08:32 run (07038ba exe still in place; restored to the faa5eb8 exe afterwards): jitter present; the
  particle patch was not applied (57 writes), so not a test of it.
- 2026-12-13 11:12 run: particle patch back (62 writes): jitter still there; the user describes it as a transient
  after facing the heavy view (~10 s), back at lower amplitude with slow camera moves; settings A/Bs (Reflex / precise,
  VSync, binary cache, warm-up) change nothing.
- 2026-12-13 11:47 dev run with frame rows (dynamic shadows): jitter windows, then flat (Evidence).
- 2026-12-13 12:00 dev run, shadows 1024: the jitter never goes away (the user); measurements in Evidence.
- 2026-12-13 the 2.5.2 pre-release unpacked to `C:\Users\Ty\MediEvil\medievil-2.5.2-preview` (portable: its own
  launcher settings; the current medievil.ini, extra-env.txt and saves copied; DLSS 310.9.16 DLL added) for the
  reference run. 12:45 run: the jitter is there too (the user).
- 2026-12-13 14:03 WPR (CPU) and 14:36 Nsight runs: the steady jitter is GPU-side time per frame plus GPU idle
  gaps at the frame boundary; nothing else on the CPU or the GPU interrupts the game.
- 2026-12-13 15:31 521fd14: submission marks (`GOW3_FLIP_TRACE_SUBMITS`, dev build); 15:35 run: the gaps are the GPU
  waiting for stage B's whole-frame submission at the flip.
- 2026-12-13 15:55 run with the High performance power plan: jitter still there (the user). Windows updates
  KB5135565 / KB5137299 (12-11 reboot) and KB5143899 (12-12 reboot) are the system changes since the flat 12-06
  session; the user does not want them rolled back.
- 2026-12-13 17:01-18:12: counters run, JitterPmc run, fault / image tables (afafb06): the jitter phases are a
  write-fault storm; the "beam / trail into former shadow-map memory" reading was overturned the same day (Now).
