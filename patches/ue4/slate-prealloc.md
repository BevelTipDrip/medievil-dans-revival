---
id: slate-prealloc
title: "UI vertex buffer: GOW3_SLATE_VERTICES lowers Slate's preallocated vertices in the override pak (experiment)"
digest: "Experiment, off unless set: the game locks a 50,000-vertex UI buffer once a frame and each lock allocates the whole buffer anew (2.2 MB commit + release + upload); a lower minimum lets the buffer be only as large as the UI has needed. Run once (2026-12-15): menu upload checks 2,000 -> 43 KiB a frame, level 2,750 -> 900."
area: ue4
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - 0c790557
  - 725790f
files:
  - scripts/ue4_override.py
symbols:
  - apply
  - set_values
switches:
  - GOW3_SLATE_VERTICES
tests: []
docs: []
depends_on: []
related:
  - "[[upload-hash]]"
  - "[[ue4-cvars-tool]]"
  - "[[M1]]"
  - "[[decommit-keep-access]]"
checked: 2026-12-16
---
## What it does

**Default since 2026-12-16 (0c790557, the user's decision):** launcher Performance "Small UI vertex buffer"
(`perf_ui_buffer`, on by default; `graphics_options.PERF_ON_SWITCHES` sets `GOW3_SLATE_VERTICES=100`, run.py passes it to
`ue4_override.apply`). Off: nothing is written. Applies on every platform and both game versions; not run on the
Deck or on 01.00.

`GOW3_SLATE_VERTICES=<100..1000000>` (extra-env.txt) makes `ue4_override.apply` write
`[SlateRenderer] NumPreallocatedVertices=<n>` into the override pak's `Engine/Config/PS4/PS4Engine.ini`. The run log
prints `UI vertex buffer: NumPreallocatedVertices=<n>`. Unset: nothing is written (the game's 50000 applies).

Why (issue graveyard-static-jitter, 2026-12-15): in build 01.02 the Slate buffer update (RHI command 0x194a5b0,
queued by 0x1939cc0) write-locks the UI vertex and index buffers once per Slate draw. The shared lock 0x687a40
ignores the requested size and allocates a new block of the buffer's full size (0x687a78), freeing the old one at
frame end. With the game's `BaseEngine.ini` value 50000 that is 2,000,000 bytes of vertices plus a 256 KiB index
block every frame: pool commit, decommit, range marked written, upload.

## Invariants

- The value is only a minimum: the buffer grows to `max(needed, minimum)` and never shrinks, so the UI cannot run
  out of vertices; a low value means more buffer re-creations when a heavier screen first appears (Epic's own
  comment in BaseEngine.ini: resizes can hitch).
- Only `BaseEngine.ini` sets the key among the game's 29 ini files (checked in the 01.02 paks), so PS4Engine.ini wins.
- Boot-time only.

## Interactions

- [[upload-hash]] hides the same redundant uploads on stage B's side; judge this switch with the hashing off or by
  the pool commit sizes.

## Evidence

- Static: research-data/ghidra/pool/dec-7.txt .. dec-9.txt. Run 2026-12-15 17:33 (dev f3015fd): 23,807 write-lock
  commits averaging 1.92 MiB from guest+0x194a5f3, about one a frame.
- Run 2026-12-15 17:57 (dev 725790f, GOW3_SLATE_VERTICES=100; menu, map, Graveyard, 2 min 45 s; log line present,
  exit 0, the user reported no problem). Against the 2026-12-14 20:51 dev run (same route, hashing + audit on in
  both; views not matched, so level figures are indicative):
  main menu: bytes the hashing had to check 2,000 -> 43 KiB a frame, pages marked by ranges 490 -> 1;
  Graveyard steady: checked 2,750-3,000 -> 850-930 KiB a frame, range marks 680-730 -> 200-220 pages,
  protect pages 1,385-1,490 -> 440-500 a frame.
  Pool callers: the UI vertex lock (0x194a5f3) 25,944 commits of 64 KiB (1,621 MiB) against 23,807 of 1.92 MiB
  (44,370 MiB) at 17:33; the 256 KiB per-frame commits are gone (an index block of 32 KiB or less is never
  released); decommits 112,436 -> 55,155 MiB. So the UI needed at most about 1,600 vertices on that route.
  The user, same run, at the usual heavy Graveyard view: no noticeable jitter, little to no blips, the first-look
  spikes minimal, 0.1% lows held 230-233 (dev build; frames queued 2, dedicated core, hashing on).
  Left: temp-block pool 15,002 MiB (about 380 KiB a frame on average), 1,188 commits of about 2.2 MiB with the
  caller cut off.

- Steam Deck 2026-12-16 (release AppImage 3e0153a, game 01.02, the user's Deck settings: 60 FPS limit, render scale
  70 %, frames queued 2): run 1 with the three pool fixes (log docs/data/deck-pool-fixes-1.log: UI buffer line, both
  eboot patches in the patch list, no fault / assertion line), run 2 with `GOW3_UPLOAD_HASH=1` added
  (docs/data/deck-pool-fixes-hash-1.log). The user: "Everything looks like it worked"; the Deck "performs fairly
  well right now" and gets targeted patches later. Release build: no audit, no frame figures.

## History and pitfalls

- 2026-12-15 18:38 run (13 min, same switches plus temp-pool-keep): the UI vertex lock averaged 314 KiB (164,395
  commits, 50,415 MiB) and a second per-frame block of about 98 KiB appeared (159,675 commits, caller cut off:
  inferred the index buffer, now over the 32 KiB keep limit). The buffer is grow-only, so one heavy UI screen raises
  the per-frame cost for the rest of the session. Steady heavy view: 1,090 KiB a frame to check, 262 pages marked,
  against 850-930 / 200-220 in the shorter 17:57 run. Still well under the original 2,750-3,000 KiB.

- Not established: how many vertices the game's UI needs at its peak (map screen, inventory).
