---
id: lds-barriers-non64
title: "Shared-memory barriers for 64-thread compute shaders on every GPU without 64-wide subgroups (Intel Arc bands on Dan, issue #10)"
digest: Never turn the barrier pass off where it runs today (PS4 shaders rely on it); the flag is in Shader::Profile, so a change clears and rebuilds the pipeline cache
area: stage-b
status: active
platforms: all
default_windows: on
default_deck: off
origin: ours
class: G
commits: []
files:
  - gpu/shadps4/video_core/renderer_vulkan/vk_pipeline_cache.cpp
symbols:
  - needs_lds_barriers
  - IsSubgroupSize64Supported
switches:
  - GOW3_LDS_BARRIERS
tests:
  - "issue #10"
docs:
  - plan-work-queue.md
depends_on: []
related:
  - "[[hdr-output]]"
checked: 2026-11-30
---
## What it does

The PS4's compiler leaves barriers out of compute shaders whose workgroup is one 64-thread wave: there the wave runs in
lockstep. Upstream shadPS4's pass (`shared_memory_barrier_pass.cpp`, PR #4941, in our vendored base) puts them back,
but its profile flag `needs_lds_barriers` was set for NVIDIA and Apple's KosmicKrisp only. A GPU that cannot run 64
threads as one subgroup races on shared memory without them.
- MediEvil: shadow data comes out wrong in rows, as dark horizontal bands on Dan and on the ground and walls in his
  shadow (the shadPS4 v0.18.1 progress report shows the same before / after).
- Intel Arc (at most 32 wide) skipped the pass: issue #10 (Arc 130V), upstream-port #80 and #59 (Arc A770).

Since 2026-11-30 the flag is also set when `!IsSubgroupSize64Supported()` (subgroupSizeControl with a maximum subgroup
size of 64). Intel gets the pass; NVIDIA and KosmicKrisp keep it; AMD (64-wide, no race) is unchanged.
- `GOW3_LDS_BARRIERS=0/1` overrides.
- Start-up line: "GPU: shared-memory barriers for 64-thread compute shaders on|off (subgroup size N, 64-wide
  supported|not supported[, GOW3_LDS_BARRIERS])".

## Invariants

- The flag is part of `Shader::Profile`, which the pipeline cache stores. A changed profile makes the cache clear
  itself and rebuild ("Pipeline cache isn't compatible with current system"). Intel players rebuild once after
  updating; a test with the override should run with `GOW3_PIPELINE_CACHE=0` and `GOW3_PIPELINE_BINARIES=0`.
- Never turn the pass off where it runs today: the PS4 shaders depend on the missing barriers being added.

## Interactions

- Upstream #5429 (LocalInvocationId.y/z constant in 64x1x1 workgroups: needed barriers in uniform regions) and #5285
  (subgroup barriers where the pass does not run) are not ported. Decision 2026-12-01 (the user): not needed for
  MediEvil, no bands or shadow dots on the 4090, the Deck or from AMD users; port only if a report shows them
  (#5429 for bands on Intel / NVIDIA, #5285 for dots or grain on AMD / Deck), or if the GPU core is reused for
  another game.

## History and pitfalls

- 2026-11-30: research found #4941 via the shadPS4 blog; the fork the user had seen (AleksanderDishnica/shadPS4) had
  no change for it (it was built on a base that already had #4941).
- First lead was clip-distance emulation (also NVIDIA-only, upstream #3958); not needed here.

## Evidence

- Confirmed 2026-11-30 on the RTX 4090: `GOW3_LDS_BARRIERS=0` (caches off) brought the same bands on Dan (the user).
- Fix built 2026-11-30; to be confirmed by the Intel reporter (issue #10).
