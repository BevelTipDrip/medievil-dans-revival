---
id: shader-precompilation
kind: issue
title: "Shader pre-compilation ahead of time from the game files (issue #6)"
state: in progress
opened: 2026-11-30
updated: 2026-12-10
aliases:
  - "issue #6"
  - asset warming
cards:
  - "[[pipeline-warmup]]"
---
## Now (2026-12-10)

Solved in other ports; the user researches how they do it (2026-11-30). Related: an "asset warming" idea for streaming
stutter. Since then (card pipeline-warmup): the shader cache warm-up at start is on by default (2026-12-09) with a
translator fingerprint, and warmed pipelines keep the vertex stage's fetch shader (2026-12-10); that warms only what a
previous session translated, not shaders never seen.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #6.
- Card pipeline-warmup; plan-gpu-profiling.md (first-use translation behind the post-load blips).

## Timeline

- 2026-11-30: triaged: the user researching.
- 2026-12-08: first-use shader translation found behind post-load blips (plan-gpu-profiling.md).
- 2026-12-09: warm-up on by default (card pipeline-warmup).
- 2026-12-10: fetch-shader fix for warmed pipelines (7fe332b), run.
