---
id: sv-frame-time-waves
kind: issue
title: "Sleeping Village frame-time waves, GPU usage in the 70s: the game thread sets the frame time (P18)"
state: parked
opened: 2026-11-15
updated: 2026-11-29
aliases:
  - P18
  - Sleeping Village waves
cards:
  - "[[nav-purge-nofence]]"
  - "[[rhi-pending-deletes-nofence]]"
  - "[[task-queue-fences]]"
  - "[[hzb-remap]]"
  - "[[early-label]]"
  - "[[physx-queries]]"
  - "[[ak-reverb-gate]]"
  - "[[dan-trace]]"
docs:
  - study-npc-tick-rate.md
  - study-sv-hotspots.md
  - study-sv-critical-path.md
  - study-early-display-release.md
  - study-sv-gpu-gaps.md
  - study-physics-ai-tick.md
  - study-sv-vs-other-level.md
---
## Now (2026-11-29)

Paused 2026-11-25 for the v2.5.0 start-up reports; not in the current order. Found: Sleeping Village's game thread is
+0.6-1.3 ms a frame heavier than another level, the largest SV-only part collision (PhysX sweeps / overlaps 3-6x); in
SV fights the game thread sets the frame time and the GPU starves. Not a regression (the bestrun build behaves the
same). Built and on: the nav purge and RHI pending deletes without fences. Of the next steps: early display release
(P20's version, card early-label) rejected 2026-11-28, Reflex markers retired 2026-11-29. Left: the game CPU side (our
locks per UObject create / destroy and PhysX query, the FindFunctionByName rwlock, per-tick path objects, NPC tick
throttling) and the targeted wall-swing capture.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Performance deep dive (2026-11-23)" P18 and "Found on the way",
  "Frame-time waves in one spot" (2026-11-15).
- research-data/sv-hunt-20261125/ (frame stats, wait trace, flip traces, WPR sv-trolls-1125-1/2, sv-navpatch-1125-1/2,
  session-20261125-1219..1224).
- study-sv-vs-other-level.md "Where this left off" (the user's readings, proposals, open questions).

## Timeline

- 2026-11-15: frame-time waves in one Sleeping Village spot, worse while turning (the user); gone after the mouse
  diagnostics were gated (95a5487); not proven causal ("run, partly open").
- 2026-11-25: found at the Trolls Head (4K DLSS 75 %, 237 cap), a release blocker for v2.5.0 (the user). Confirmed:
  occlusion healthy; in wave windows the game sends 6.7 submissions a frame vs 4.0 and stage A runs dry: the CPU side
  is late.
- 2026-11-25: run 2: one game thread 18 % -> 100 % busy in the navigation ActivePaths purge (two mfences per entry)
  (found); run 4 with the patch: that loop gone, the waves remain in fights (run).
- 2026-11-25: nav purge on by default (09e5878), RHI pending deletes (c2b0d17, on), task-queue fences (56ecb95,
  experimental, off); run 5: frames over 6 ms ~17 / min vs ~64.
- 2026-11-25: critical path (the user's reading): Reflex waits for a GPU that starts each frame late; the late start
  comes from the game thread and from our display-buffer coupling.
- 2026-11-25: not a regression (the bestrun build 21886b6 the same); run 6 GPU gaps; SV vs another level: collision
  3-6x, AI not larger; paused for the v2.5.0 reports.
- 2026-11-26: Grain Grinder and pushables fixes run; Wwise reverb gate on by default (card ak-reverb-gate); PhysX
  query stats v2 and the Dan state trace (dev tools).
- 2026-11-28: early display release (card early-label, P20's F1 runs): rejected (worse lows and pan judder).
- 2026-11-29: Reflex marker work (R1 / R2) retired: LOW queue priority + plain Reflex the best configuration (code
  commit e078578).
