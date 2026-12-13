---
id: renderdoc-black-start
kind: issue
title: Black start with blue highlights in RenderDoc runs on a warm shader cache
state: parked
opened: 2026-11-14
updated: 2026-12-13
aliases: []
cards:
  - "[[pipeline-warmup]]"
  - "[[renderdoc-capture]]"
---
## Now (2026-12-13)

Parked: not seen in a while, unknown whether resolved (the user, 2026-12-13). The warm-up fixes since
(translator fingerprint, fetch-shader fix; card pipeline-warmup) may have removed it; a RenderDoc run on a warm cache
would settle it.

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
- 2026-12-13 (the user): not seen in a while; unknown whether resolved.
