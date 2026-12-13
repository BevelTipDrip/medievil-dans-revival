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

Next: a reference run with the 2.5.2 pre-release (v2.5.2, 4b1a958; the user would rather have a newer build after
it) at the same spot and settings, compared with the 12:00 run on the same measures (present intervals, stage B's
hand-off, present preparation, the present thread's wait). Proposed, not built: dev-only flip-trace marks inside
the present preparation (free-frame wait, GPU fence wait, image update) and inside `Present()` (acquire, blit
submit, limiter / Reflex wait, submit lock). Old flip traces and run logs are not used for conclusions: they lack
the spot and what the user was testing (the user, 2026-12-13).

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
  reference run.
