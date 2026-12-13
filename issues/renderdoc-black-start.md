---
id: renderdoc-black-start
kind: issue
title: Black start with blue highlights in RenderDoc runs on a warm shader cache
state: open
opened: 2026-11-14
updated: 2026-12-10
aliases: []
cards:
  - "[[pipeline-warmup]]"
  - "[[renderdoc-capture]]"
---
## Now (2026-12-10)

Every incident was a RenderDoc run with a warm cache; cold-cache RenderDoc runs clean (4 of 4) and normal runs never
showed it. Under RenderDoc the driver's pipeline binaries are hidden, so the start takes the cache warm-up path, which
upstream noted "drew levels black with red outlines". Also a player risk: any driver without VK_KHR_pipeline_binary
takes that path. Since then (card pipeline-warmup, 2026-12-08..10) the warm-up got a translator fingerprint and the
fetch-shader fix, and the card says these incidents may be the same stale-cache effect. No RenderDoc re-test is
recorded.

## Ruled out

- Output-size-dependent SPIR-V in the cache (the first filing, wrong): a run without RenderDoc on the cache a broken
  run left was normal; the broken run rewrote no .spv.
- Background and parallel warm-up off did not stop it.

## Evidence

- Work queue row (history): "Black start with blue highlights in RenderDoc runs".
- Capture sleeping-village-gate_frame4137.rdc (broken state); the cache backups were deleted 2026-11-21 (C: full).

## Timeline

- 2026-11-14 / 15: incidents in RenderDoc runs (22:0x, 02:0x, step-by-step retries); cold-cache runs clean (found).
- 2026-11-21: cache backups deleted at the user's request.
- 2026-12-08 / 09: warm-up on by default with a translator fingerprint (card pipeline-warmup).
- 2026-12-10: warmed pipelines keep the vertex stage's fetch shader (7fe332b, fix built, run).
