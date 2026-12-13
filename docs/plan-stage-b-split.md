# Plan: stage B's work across threads (feasibility study)

Status: study, 2026-10-19. Nothing built. Parent: [START-HERE.md](START-HERE.md). Evidence: profile T-P3 (below) and a
read-only code map of stage B (a sub-agent's report, references checked where quoted). Related:
[plan-gpu-threading.md](plan-gpu-threading.md) (Bloodborne's items; its #8 is the Vulkan recorder, not stage B).

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Why](plan-stage-b-split/plan-stage-b-split-01-why.md) · 2026-10-19
- 02 · [Profile T-P3 (2026-10-19 21:00-21:02, launched by Claude with the user's go; build `32eaea9`; `-Samples`; log `data/t-p3-stageb-profile.log`, samples in `research-data\samples\t-p3-stageb-profile`)](plan-stage-b-split/plan-stage-b-split-02-profile-t-p3.md) · 2026-10-19
- 03 · [Stage B's per-draw path (code map; `vk_rasterizer.cpp` = R)](plan-stage-b-split/plan-stage-b-split-03-stage-bs-per-draw-path.md) · 2026-10-19
- 04 · [Options](plan-stage-b-split/plan-stage-b-split-04-options.md) · 2026-10-19
- 05 · [Order](plan-stage-b-split/plan-stage-b-split-05-order.md) · 2026-10-19
- 06 · [T-W1: frames queued 2 (2026-10-19 21:12-21:16, launched by Claude with the user's go; build `3b30fe9`; log `data/t-w1-frames-queued.log`)](plan-stage-b-split/plan-stage-b-split-06-t-w1-frames-queued-2.md) · 2026-10-19
- 07 · [T-W2: targeted end-of-pipe wait, queries on (2026-10-19 21:17-21:21, launched by Claude with the user's go; build `3b30fe9`; log `data/t-w2-eop-targeted.log`)](plan-stage-b-split/plan-stage-b-split-07-t-w2-targeted-end.md) · 2026-10-19
- 08 · [T-W2b: queries off, W2 A/B (2026-10-19 21:33-21:38, launched by Claude with the user's go; build `f748f80`; log `data/t-w2b-queries-off.log`)](plan-stage-b-split/plan-stage-b-split-08-t-w2b-queries-off-w2.md) · 2026-10-19
- 09 · [D3: downloads on a readback queue (built `5a5d73f`)](plan-stage-b-split/plan-stage-b-split-09-d3-downloads-on-a-readback.md) · 2026-10-19
- 10 · [T-D3b: downloads on the readback queue (2026-10-19 22:14-22:21, launched by Claude with the user's go; build `1afe70a`; log `data/t-d3b-readback-queue.log`)](plan-stage-b-split/plan-stage-b-split-10-t-d3b-downloads.md) · 2026-10-19
- 11 · [T-T1: GPU write twins (2026-10-19 23:10-23:16, launched by Claude with the user's go; build `2a40666`; log `data/t-t1-twins.log`)](plan-stage-b-split/plan-stage-b-split-11-t-t1-gpu-write-twins.md) · 2026-10-19
- 12 · [L2 / T-L2: region caches that answer during writes (2026-10-19 23:23-23:30, launched by Claude with the user's go; build `03c363b`; `-Samples`; log `data/t-l2-region-buckets.log`)](plan-stage-b-split/plan-stage-b-split-12-l2-t-l2-region-caches.md) · 2026-10-19
- 13 · [T-S1: stage B's time per packet (2026-10-19 23:33-23:41, launched by Claude with the user's go; build `c4bf2dc`; `GOW3_SECTIONS=1`; log `data/t-s1-sections.log`)](plan-stage-b-split/plan-stage-b-split-13-t-s1-stage-bs-time.md) · 2026-10-19
- 14 · [T-S2: small host copies to the copy threads (bit 19) (2026-10-19 23:43-23:49, launched by Claude with the user's go; build `c4bf2dc`; log `data/t-s2-small-copies.log`)](plan-stage-b-split/plan-stage-b-split-14-t-s2-small-host-copies.md) · 2026-10-20
- 15 · [T-S3: Record calls and ordered tasks (2026-10-19/20 23:57-00:02, launched by Claude with the user's go; build `ba9c433`; log `data/t-s3-record-tasks.log`)](plan-stage-b-split/plan-stage-b-split-15-t-s3-record-calls.md) · 2026-10-20
- 16 · [T-E1: end-of-shader fences deferred + W2 (2026-10-20 00:05-00:13, launched by Claude with the user's go; build `cb1da6c`; log `data/t-e1-eos-deferred.log`)](plan-stage-b-split/plan-stage-b-split-16-t-e1-end-of-shader.md) · 2026-10-20
- 17 · [T-HZ1: UE4's HZB occlusion (2026-10-20 00:22-00:27, launched by Claude with the user's go; build `852ec13`; log `data/t-hz1-hzb.log`)](plan-stage-b-split/plan-stage-b-split-17-t-hz1-ue4s-hzb-occlusion.md) · 2026-10-20
- 18 · [T-HZ2b: HZB with precise readbacks (2026-10-20 00:28-00:33, launched by Claude with the user's go; build `a968802`; log `data/t-hz2b-hzb-precise.log`)](plan-stage-b-split/plan-stage-b-split-18-t-hz2b-hzb-with-precise.md) · 2026-10-20
- 19 · [T-HZ3: HZB + precise readbacks + R1 (2026-10-20 00:37-00:41, launched by Claude with the user's go; build `9dea0af`; log `data/t-hz3-readback-submit.log`)](plan-stage-b-split/plan-stage-b-split-19-t-hz3-hzb-precise-readbacks.md) · 2026-10-20
- 20 · [Defaults verified in a normal launch (2026-10-20 00:47-01:09, the launcher started by Claude with the user's go, without lab variables; build `c8615ea`)](plan-stage-b-split/plan-stage-b-split-20-defaults-verified-in-a-normal.md) · 2026-10-20
- 21 · [T-HZ4: HZB remap (2026-10-20 20:00-21:48, launched by Claude with the user's go; builds `aceb5a4`, `53ade79`, `dfdc5fe`; logs `data/t-hz4*.log`)](plan-stage-b-split/plan-stage-b-split-21-t-hz4-hzb-remap.md) · 2026-10-25
