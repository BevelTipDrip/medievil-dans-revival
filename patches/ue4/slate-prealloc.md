---
id: slate-prealloc
title: "UI vertex buffer: GOW3_SLATE_VERTICES lowers Slate's preallocated vertices in the override pak (experiment)"
digest: "Experiment, off unless set: the game locks a 50,000-vertex UI buffer once a frame and each lock allocates the whole buffer anew (2.2 MB commit + release + upload); a lower minimum lets the buffer be only as large as the UI has needed. Built, not run."
area: ue4
status: experiment
platforms: all
default_windows: off
default_deck: off
origin: ours
class: M
commits:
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
checked: 2026-12-15
---
## What it does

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
- Not run yet with the switch on.

## History and pitfalls

- Not established: how many vertices the game's UI needs at its peak (map screen, inventory).
