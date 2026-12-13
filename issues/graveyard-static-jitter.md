---
id: graveyard-static-jitter
kind: issue
title: "Persistent frame-time jitter in views that were flat (static Graveyard view: 0.1% lows ~230 -> ~180-195)"
state: open
priority: high
order: 0
opened: 2026-12-12
updated: 2026-12-13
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
## Now (2026-12-13)

The static Graveyard view the user tests most (4K, DLSS 75%, 237 FPS cap, RTX 4090, GPU at ~100%) held 0.1% lows
near 230 until about 2026-12-11; since then a persistent jitter of frames just over the cap (RTSS 2026-12-13 08:32:
234 cur, 221.9 avg, 1% low 202.5, 0.1% low 192.6; the frame-time graph a dense row of small spikes). It is on every
map, in places that were flat. It is a transient (the user, 2026-12-13): walking to the heavy view and facing it brings the jitter for ~10 s,
then the line goes flat apart from an occasional blip; slow camera moves that keep the view bring it back at lower
amplitude; the user suspects asset loading. The 11:12 flip trace agrees: after a load at 44 s, 2 s windows with
8-30 % of frames over 4.6 ms for ~20 s, again after the next load until ~98 s, then flat at 4.22 ms. Present with the
release exes of faa5eb8 (built 2026-12-11 22:27) and 07038ba
(2026-12-11 02:49); not with the 2.5.0 release (the user, three runs). Cause open. The user's lead: a change in the
render pipeline (barriers, drains, transfers, shader cache warm-up / streaming, readbacks, occlusion) making a part of
rendering slower than before. A second lead (the user, 2026-12-13): the DeltaTime bank
([[dt-bank]], [[deltatime-bank-vrr]]), on by default since 2026-12-06 (ef6c374); it was on in every run since
2026-12-09, the flat ones included, and its code has not changed since, so profiling has to show it. Next: profiling (per-pass GPU timing; the CPU side looked at more deeply than one 4 s
window).

## Ruled out (and how far)

- The three newest barrier changes, all off at once (`GOW3_EAGER_READS=0`, `GOW3_SEPARATE_MIPS=0`,
  `GOW3_DISJOINT_UPLOADS=0`; 2026-12-12 07:24 run, 100% TAA, which the user says costs the GPU about what DLSS 75%
  does): jitter still there. Also the 07038ba exe has none of them.
- View distance: the user changed it 1 -> 2 -> 1; jitter at 1.
- HDR off, and the DXGI low-priority present ("Steadier frames through DXGI") off (the user, 2026-12-12): no change.
- Driver and OS: NVIDIA 616.92 and Windows 10.0.26300 unchanged since 2026-11-27 (run logs).
- In the 2026-12-12 07:53 WPR capture (4 s, 07038ba exe): no GPU idle waiting for our submissions or for semaphores,
  no video memory paging, the three other GPU queues of ours unchanged between normal and slow frames.
- The 1/30 particle fixed-step patch (removed by 07038ba): put back for the 2026-12-13 11:12 run (62 writes,
  `GOW3_PARTICLE_SINGLE_FIXED=1`, current release exe): jitter still there (the user). Ruled out.
- Reflex vs precise limiter, VSync on / off, pipeline binary cache off, "prepare saved shaders" off (the user,
  2026-12-13): jitter in every combination.
- (earlier note) **Not tested yet:** putting back the 1/30 particle fixed-step patch (removed by 07038ba). It was in every run from
  2026-12-06 to 2026-12-11 02:41 (62 patch writes) and in none since (57). The 2026-12-13 08:32 test run did not have
  it (57 writes: the launcher's saved selection lacked it), so it says nothing about the patch.

## Evidence

- WPR `D:\MediEvil-archive\research-data\wpr\Graveyard-Jitter-DLSS-75-20261212-075334.etl` with flip trace
  `flip-trace-20261212-074514.csv` (07038ba exe), ETW 233.6-237.4 s: the game's main GPU hardware queue is executing
  100% of the time in normal and slow frames; slow frames (> 4.7 ms, 56 of 704) carry ~0.6 ms more GPU execution
  (4.87 vs 4.25 ms). Stage A / B and the recorder finish within the frame, scheduling delays <= 0.15 ms. The user
  (2026-12-13): not convinced the cause is not on the CPU / pipeline side; one 4 s window is not enough. Scripts:
  per-queue replay `gpu_queue_frames.py`, paging `gpu_paging_frames.py` (session scratchpad, to move to the code
  repo's research/tools).
- Flip traces, steady 5 s windows (no frame > 12 ms), frames > 4.9 ms per minute: 2026-12-10 22:14 release run 1.0;
  2026-12-12 03:34 17.0; 2026-12-12 07:24 582 (areas not marked in these runs, so only indicative).
- Sleeping Village frame rows (2026-12-12, dev): over-budget frames there are stage B load (draws) and UE4 garbage
  collection every 61 s; a separate matter (work queue item 3), but the same runs.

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
