Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 06

## 4. Pull request proposal

All PRs: one `feat/<topic>` branch cut from `main` fast-forwarded to `upstream/main` (`d4c9cf4`), the change
re-applied by hand or cherry-pick and squashed, a `pr-<topic>.md` record from [pr-template.md](../pr-template.md), clean
CLANG64 build, `bash build.sh --test` (12 Python tests already fail on clean upstream: GoW3 patch fixtures, Linux
packaging, launcher versions; note them, do not fix them in these PRs), and an in-game check **on 1.3.5** by the user
before the go. Upstream now defaults to 60 FPS: performance checks need `engine_fps` 120 or 240 to show anything.

Rebase check method: `git log main..upstream/main --stat`, `git diff main upstream/main --stat` (27 files), a
simulated merge of `lab` into `upstream/main` (`git merge-tree --write-tree`: conflicts in `vk_runtime.cpp`,
`vk_scheduler.cpp`, `image_view.cpp`, `texture_cache.cpp`, `run.py`), and per-commit `git apply --check -3` against
`upstream/main` in a scratch index. Files upstream touched in 1.3.3-1.3.5 that our fixes also touch:
`videoout/driver.cpp`, `vk_rasterizer.cpp`, `vk_runtime.cpp/.h`, `vk_scheduler.cpp/.h`, `vk_draw_pipe.h`,
`texture_cache.cpp/.h`, `image.cpp`, `image_view.cpp`, `run.py`, `patches/MediEvil.xml`, `scripts/ue4_override.py`.

Order: visible bugs and crashes first, then frame pacing by value / risk, then memory, then tooling.

| # | Title | Commits | Depends on | Rebase onto `d4c9cf4` | Conflicts |
|---|---|---|---|---|---|
| 1 | Liverpool: drain the draw pipe before every queued command | `bc0e1d6` | none | applies cleanly | none textual; overlaps 1.3.4's `SyncWithDrawRecorder` in purpose |
| 2 | Depth buffers: apply shader writes to the stencil plane | `769de12` + `423efc7` (squash) | none | yes | `vk_runtime.cpp` (adjacent to 1.3.4's `ClearVolumeSlices`), `vk_rasterizer.cpp/.h`, `gow3_toggles.h` (lab-only neighbouring bits): small, by hand |
| 3 | Texture cache: render targets made where an unmap freed images skip the first upload | `1024224` + `d9949cb` (squash), without the stats | none | yes | `texture_cache.cpp/.h` (1.3.4 changed `FindImage`, `FindDepthTarget`, GC); the commit also leans on lab stats (`CACHE_STAT`, `unmapped_recently`): rewrite needed |
| 4 | Buffer cache: guest libc writes into shader-written memory without a GPU wait | `1bc2dda`, rewritten without `057afc6` / `537d86e` diagnostics | none | yes | `driver.cpp` (stats line), `buffer_cache.cpp/.h`, `gow3_toggles.h`: by hand |
| 5 | Runtime: validate rwlock handles through a hash set | `cf9e201` | none | applies cleanly | none |
| 6 | Runtime: memory pool free-page search starts at a per-chunk hint | `2097554` (+ the equivalence check as a test) | none | applies cleanly | none |
| 7 | regs: scan dirty register blocks by word | `5cd037e` | none | applies cleanly | none |
| 8 | Runtime memory (Windows): keep pool views across a decommit | `40a416a` + `3c5704e` (squash), without `2618b9c` stats | none (6 touches the same file, different functions) | yes | `src/runtime_memory.c` context from the lab diagnostic `2618b9c`: by hand |
| 9 | Native 4K: boot at 4K (only if 1.3.5's #11 fix is not enough) | `ebf85f4` | upstream test first | yes | `run.py`: 1.3.3 rewrote the same block (eboot check, `GOW3_INTERNAL_WIDTH/HEIGHT`) |
| 10 | Windows: minidump on a fatal fault | `b01661e` + `5247265` (squash) | none | applies cleanly | none |
| (11) | Optional: `GOW3_UE4_CVARS`; `GOW3_RENDERDOC`; issue reports (intro movie, occlusion queries, S1) | `b2f9d26`, `d560f43` | none | clean | none |

### PR 1. Liverpool: drain the draw pipe before every queued command

- **Why first**: crash / freeze, 12 lines, the root cause, attributed Bloodborne code.
- **Framing for upstream**: their 1.3.4 / 1.3.5 work catches stage A recording while stage B has queued draws, and
  logs when it cannot wait ("Scheduler: recorded while the draw recorder had queued draws", under the texture cache
  lock). Ours closes the window where such commands start: `ProcessCommands` checked `num_commands` once.
- **Verify**: on 1.3.5 without the PR, Graveyard idle 15+ min with the two-stage pipeline on: count "recorded while
  the draw recorder had queued draws" / "landed in another chunk" lines; with the PR, the same run should show none
  and the `Draw pipe:` line's drains by reason show `commands` ~tens per second (ours: ~37/s, 0.1% of stage A).
  No fault, no freeze.
- **Risk**: low. If 1.3.5 alone already shows zero such lines over long runs, offer it as hardening with the analysis.

### PR 2. Depth buffers: apply shader writes to the stencil plane

- **Verify**: Dan standing near a torch in the Graveyard start area (the user's persistent repro): no black box on the
  ground; toggle bit 59 brings it back. Log: "Stencil plane ... rewritten by a shader" only for non-fill writes (none
  expected in MediEvil). A RenderDoc capture of the shadow mask (as in `v4-shadow_frame14784.rdc`) is the strongest
  proof for the record.
- **Risk**: medium-low; it changes stencil contents for every game using this port's depth path, only after a
  whole-plane rewrite.

### PR 3. Render targets made where an unmap freed images skip the first upload

- **Verify**: start area, swing the camera so the first torch enters the view repeatedly. With `GOW3_FRAME_STATS=1`
  the stall / pacing lines show the worst frame per window (ours: 19-20 ms → 7-12 ms) and image upload bytes drop
  (64 + 32 MiB per torch before). Bit 61 A/B live. Check torches, glow, heat haze unchanged.
- **Interaction**: upstream 1.3.4's GC now follows the driver's memory budget; that frees images by budget, not by
  unmap, so it should not mark targets Undefined, but the rewrite must keep the flag tied to `UnmapMemory` only.

### PR 4. Guest libc writes into shader-written memory without a GPU wait

- **Highest value, highest risk** of the pacing fixes. Live A/B of bit 63 with the 4K boot: **done, T-D2c**
  (2026-10-19; the user: "D2 definitely stays in"). Include **D2b** (`42a4943`): T-D2c showed D2 alone left the
  bytes it wrote marked GPU-only, so the game's inlined copies (guest+0x68e109) downloaded 5-10/s; with D2b, T-D2d:
  heavy view 0 downloads, stddev 0.32-0.48 ms, p99 8.6-9.5 ms, 127-130 FPS (the user: "the frametimes look great").
- **Verify**: heavy long-distance Graveyard view. The PR should keep one counter: synchronous buffer downloads per
  second (lab: "Buffer downloads/s (GPU waits)", ~27/s → 0) and "precise CPU writes N (MB)"; plus frame-time stddev
  and p99 from the pacing line (lab: 1.1-1.5 → 0.34-0.68 ms, 10.9-13.0 → 8.8-9.8 ms). Watch for wrong effects.
- **Must check**: Linux build (`VirtualAlloc` in `runtime_memory.c`; use the file's existing portable allocation if
  it has one), and the cost of the bitmap check on every guest `memcpy`.

### PR 5, 6. Runtime: rwlock hash set; pool free-page hint

- Two PRs (one change each), sharing the T-R23 evidence: +17% median FPS, +13% lowest window, -13% p99 in the heavy
  view, `find_locked` and `pool_take_locked` gone from the WPR trace.
- **Verify**: `tests/test_rwlock_registry.c` (PR 5); add the 200,000-operation equivalence check as a test (PR 6).
  In game, the heavy-view FPS / p99 from the pacing line; a WPR trace if the maintainer wants the hotspot view.
- **Risk**: low; no behaviour change, no switch needed.

### PR 7. regs: scan dirty register blocks by word

- **Verify**: heavy view FPS with `GOW3_FRAME_STATS=1` (ours: ~+8%, 114-123 → 124-131 FPS); the gain is specific to
  libc++ builds. No switch: identical behaviour.

### PR 8. Runtime memory (Windows): keep pool views across a decommit

- **Verify**: steady play several minutes in a level: no 2-5 s bursts of unsteady frame times; the PR should carry a
  minimal counter (host views live, kept / reused per report) in place of the lab's `GOW3_HOST_MAP_STATS`. Bit 31
  restores the old path.
- **Risk**: medium-high (core memory mapping, Windows only). Last of the fixes; ask the user for one long session
  (30+ min) before proposing.

### PR 9. Native 4K boot (conditional)

- First, one run of upstream 1.3.5 at `4K_native` with the DualSense: main menu, options, debug menu. If navigation
  works, drop this PR (offer only the `video_out.cpp` hardening: refuse-warning and invalid-handle close, as its own
  tiny PR, if the maintainer wants it). If it does not, propose the 4K boot as an alternative to the live change,
  rebased onto 1.3.3's eboot check in `run.py`.
- **Verify**: log `Patches: ... '4K display metrics at boot'`, no `Native output: r.SetRes`, no `second open refused`;
  menus navigable at 4K.
- Related idea (the user's, not started): replace fixed 01.00 addresses (r.SetRes, 4K pool) with pattern scans.

### PR 10. Minidump on a fatal fault

- Record exists ([pr-crash-dump.md](../pr-crash-dump.md)). Missing proof: `build.sh --test`, a real crash through the
  fallback path. Upstream 1.3.2 added crash reports and 1.3.3 / 1.3.4 added scheduler diagnostics with backtraces;
  a dump complements them.

### Not proposed

V3 (upstream has it), B1 / D1 / P2 (no gain or worse stutter), the reverted changes, the diagnostics, `research/`.

One note on V3, an inference to check, **not a tested result**: our variant restricts every 2D array view of a 3D
image to attachment use (`image_view.cpp`, `eColorAttachment | eAttachmentFeedbackLoopEXT`) and samples the volume
through its own 3D view. Per the Vulkan spec, an attachment-only 2D array view of a 2D-array-compatible 3D image needs
no `VK_EXT_image_2d_view_of_3d`, which is the condition 1.3.5 falls back on for issue #18 (sampled / storage usage on
such views, undefined without the extension). So it *should* avoid that crash, but it has never run on AMD (or Intel)
hardware, and the V3 validation-layer run is still pending. Not checked either: whether
`eAttachmentFeedbackLoopEXT` is a valid usage for these views without the extension, and our volume-slice barriers and
clears on other drivers. Before telling upstream anything: run the validation layer (`run-game.ps1 -Validation`) with
V3 on, and ideally `GOW3_NO_2D_VIEW_OF_3D`-style testing on an AMD GPU (a tester with one).
