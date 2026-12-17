---
id: upload-hash
title: "GOW3_UPLOAD_HASH: a CPU-marked page whose bytes hash as last uploaded is not uploaded again (default on Windows)"
digest: "On by default on Windows since 2026-12-16 (GOW3_UPLOAD_HASH=0 / launcher perf_upload_hash off): a slot is valid only while no other path wrote that arena page; every new arena writer must call ForgetUploadHashes; audits clean (about 565,000 pages) except 2 mismatches with the lock-range experiment on."
area: caches
status: active
platforms: all
default_windows: on
default_deck: off
origin: ours
class: C
commits:
  - 0c790557
  - c0500b2ee5
  - bbab10e73a
  - 3bd088b
files:
  - gpu/shadps4/video_core/buffer_cache/buffer_cache.cpp
  - gpu/shadps4/video_core/buffer_cache/buffer_cache.h
  - gpu/shim/gow3gpu.cpp
  - gpu/shim/core/memory.h
symbols:
  - UploadHashWanted
  - UploadHashSlot
  - ForgetUploadHashes
  - StoreUploadHash
  - FilterUnchangedUploads
  - RunHashedGuestCopy
  - HashGuestPages
switches:
  - GOW3_UPLOAD_HASH
  - GOW3_UPLOAD_HASH_AUDIT
  - GOW3_POOL_CALLERS
tests: []
docs: []
depends_on:
  - "[[D1]]"
  - "[[M1]]"
conflicts_with: []
supersedes: []
related:
  - "[[hot-pages]]"
  - "[[S2]]"
  - "[[gpu-write-twins]]"
  - "[[D2]]"
  - "[[U2]]"
  - "[[decommit-keep-access]]"
  - "[[frame-rows]]"
checked: 2026-12-14
---
## What it does

**Default since 2026-12-16 (0c790557, the user's decision):** on unless `GOW3_UPLOAD_HASH=0` (Windows only; Linux
unchanged: off). Launcher Performance "Skip unchanged uploads" (`perf_upload_hash`; off sets the variable to 0).
The audit stays a dev switch. Open follow-ups: issue upload-hash-followups.

`GOW3_UPLOAD_HASH=1` (read once; unset: off; Windows only). In `BufferCache::SynchronizeMemory`, after the tracker
reported the CPU-modified page runs of a binding, `FilterUnchangedUploads` hashes each page from the guest mapping
(`MemoryManager::HashGuestPages`, XXH3-64) and drops those whose slot in a fixed direct-mapped table (2^18 slots,
keyed by the guest page address) holds the same hash. Pages kept go through `UploadCopies` with one slot generation
each; `RunHashedGuestCopy` copies a page into a local buffer, then into staging, and stores the hash of those bytes
(`StoreUploadHash`) if the slot's generation is still the one the decision took. With it on the log has "Upload
hash: on". Frame rows (dev): `upload_hash_skipped_kib`, `upload_hash_checked_kib`.

Purpose (issue [[graveyard-static-jitter]]): UE4 decommits and recommits pool memory every frame (M1,
decommit-keep-access); each decommit marks the range CPU-modified (D1's unmap branch), so the next binding uploads it
again: 2.7 MB a frame at the Graveyard static view, 95-98% of sampled pages byte-identical to their previous upload
(`-uploads.csv`, 2026-12-13); 2.0 MB a frame already in the level-select menu.

Dev build checks (2026-12-14): `GOW3_UPLOAD_HASH_AUDIT=1` copies one skipped page in 32 (at most 2 a binding, 512
slots) from the arena into a host-readable buffer (`AuditSkippedUploads`) and compares it with the guest bytes when
the GPU has run the copy: "Upload hash audit: MISMATCH at ..." in the log (first 40) and frame rows
`upload_hash_audit_ok` / `_bad` / `_dropped`. Each audit ends a render pass: a checking run, not a timing run.
`GOW3_POOL_CALLERS=1` (`src/runtime_memory.c`) counts pool commits and decommits by guest call chain (the caller and
up to 4 return addresses scanned from its stack) and prints "Pool caller: ..." lines at exit.

## Invariants

- A valid slot means: the arena's copy of that page is the bytes that hashed to it. Every path that writes the
  arena another way must call `ForgetUploadHashes` for the range: written bindings (`ObtainBuffer`, where
  `gpu_modified_ranges` is set), precise CPU writes (`ProcessCpuWritesLocked`), a written binding's own uploads,
  twin uploads (partial pages), texel buffers that may be filled from an image (`SynchronizeMemoryFromImage`), and
  all uploads while direct arena writes (U2, `arena_mappings`) are on. A new arena writer without it draws stale
  bytes (class C).
- The hash stored is of the bytes copied into staging, not of what stage B hashed for the decision: the guest may
  write the page between the two (the page is write-protected then, so that write faults and marks it again).
- Slot generations: a decision that keeps a page clears the slot and takes `gen + 1`; a forget also bumps it; a
  store with an older generation is dropped. Two pages sharing a slot only lose each other's entry.
- Hashes are compared, not bytes: a 64-bit collision on a changed page would keep stale bytes (not checked by a
  byte compare in this prototype).
- The table is fixed-size (the S2 pitfall: no per-address table that grows or is cleared on stage B).
- Residency only grows and arena migration rebinds the same memory, so the arena keeps a page's bytes for the run.
- Guest bytes are read only through the backing view (`HashGuestPages` -> `runtime_memory_backing_run`, the audit
  through `ReadBacking`): the guest mapping can be read-protected (a pending readback) and a fault on stage B inside
  the buffer cache resolves readbacks re-entrantly (the 20:45 stop). The binding's ranges get `ResolveReadbacks`
  before they are hashed. The switch is still Windows only (`UploadHashWanted`), not tried on Linux.

## Interactions

- D1 (unmap discard) and M1 / decommit-keep-access produce the marks this answers; the tracker still clears and
  write-protects the pages before they are hashed, so a later real write is seen as before.
- hot-pages (rejected): the 2026-12-14 probe showed pages marked again and again are not rewritten in place (80,381
  pages in 150 s, 22,900 page binds a frame), so keeping them writable does not work; this compares at the upload.
- S2: small read-only ranges that take the stream copy never reach this path.
- Cost: the hash runs on stage B (about 2.7 MB a frame at the Graveyard); what it saves is the staging copy, the
  copy commands and the GPU's copies. Whether stage B comes out ahead is the first thing to measure.

## Evidence

- Built 2026-12-14 18:44 (release and dev).
- Dev run 20:33 (3bd088b, audit on, 8.5 min: level-select menu, the whole Graveyard, part of another level; the
  user saw no problems): the filter ran only in the menu (first 60 s): 2.3-2.5 MB checked a frame, 93% skipped,
  uploads 128-199 KiB a frame; audits 34,402 equal, 0 different, 0 dropped. In levels 0 bytes were checked: with
  any twin present every upload counted as a twin upload (`twinned` set by the twin pass itself). Fix built 20:44:
  only a binding that holds a twin run counts. So the levels are not tested yet.
- Dev run 20:45 (034027f): stopped after 53 s on the level-select map while moving between levels: "GPU [Debug]
  <Critical> vk_staging_buffer_pool.cpp:160 FreeDeferred: Assertion Failed! FreeDeferred on an allocation that is
  not held", exit code 23, no dump; not in any archived run. The map has twins (so the filter was off there in the
  20:33 run) and a readback every frame. Cause [inferred from the code, the next run tests it]: the filter and the
  audit read guest pages through the guest mapping; a page with a readback pending is read-protected, so stage B
  faulted inside `SynchronizeMemory` and resolved readbacks re-entrantly. Fix built 20:50: in-place hashing through
  the backing view (`runtime_memory_backing_run`), the audit's snapshot through `ReadBacking`, and
  `ResolveReadbacks` on the binding's ranges before hashing.
- Dev run 20:51 (ff81330, audit on, 2 min 24 s: main menu, the map screen with level changes, the Graveyard; the
  user: no apparent issues; exit code 0): the filter ran everywhere. Per frame: 2.0-3.4 MB checked, 81-97% skipped,
  63-637 KiB uploaded (2.5-3.7 MB in the 20:33 run's levels). Audits: 89,626 pages equal, 0 different, 0 dropped
  (~3 a frame). Stage B busy 3.29-3.63 ms at 1,360-1,520 draws with the audit's pass ends in it: about level
  with the 01:17 dev run (3.40-3.79 ms at 1,435-1,650 draws); protection calls unchanged (the tracker still
  re-protects). Not yet: other levels, combat, a long session, a release run for the frame pacing.
- Pool callers (same run): every commit comes from one game function (return address guest+0x8f812d) and every
  decommit from another (guest+0x8f890f < guest+0x8f85a7); the rest of each chain is data addresses (pool
  descriptors near guest+0x5a10808 / 0x5a10878 / 0x5a108e8), not callers. The pool at 0x2000000000 took 132,686
  commits and 130,763 decommits in 133 s (~1,000 a second each, ~0.8 MiB each, ~3.4 MiB a frame); 0x1000000000
  9,766 / 4,878; 0x3000000000 4,809 / 4,708. So the stack scan stops at the allocator: it does not tell engine
  systems apart (a real unwind from those two functions' callers would be needed).

- Steam Deck 2026-12-16 (release AppImage 3e0153a, game 01.02, the user's Deck settings: 60 FPS limit, render scale
  70 %, frames queued 2): run 1 with the three pool fixes (log docs/data/deck-pool-fixes-1.log: UI buffer line, both
  eboot patches in the patch list, no fault / assertion line), run 2 with `GOW3_UPLOAD_HASH=1` added
  (docs/data/deck-pool-fixes-hash-1.log). The user: "Everything looks like it worked"; the Deck "performs fairly
  well right now" and gets targeted patches later. Release build: no audit, no frame figures.

## History and pitfalls

- 2026-12-14: prototype agreed with the user; judge by the picture first (stale vertex data would show as broken
  geometry), then `upload_hash_skipped_kib`, stage B's upload time (`s_obt_sync`, `s_obt_upload`), GPU busy time per
  frame and the lows.
