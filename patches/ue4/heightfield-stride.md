---
id: heightfield-stride
title: "Landscape description buffer: GOW3_HEIGHTFIELD_STRIDE makes the heightfield descriptions buffer a tenth of its size (experiment)"
digest: "Experiment, off unless set, 01.02 only: one byte in the buffer's static initialiser (stride 10 -> 1). UE 4.21 sizes the buffer stride x capacity x 16 bytes although capacity already counts vectors, and relocks it whole on every distance-field pass (256 KiB commit + release + upload, about 86 a second). Run once (2026-12-16, 3 levels, 17 min): its commits are gone, audit clean, no visible issue."
area: ue4
status: active
platforms: all
default_windows: on
default_deck: on
origin: ours
class: M
commits:
  - 0c790557
  - 52f2d0ae
files:
  - patches/MediEvil.xml
  - scripts/graphics_options.py
  - run.py
  - tests/test_medievil_patches.py
symbols:
  - HEIGHTFIELD_STRIDE_PATCH
  - heightfield_stride_environment
switches:
  - GOW3_HEIGHTFIELD_STRIDE
tests: []
docs: []
depends_on: []
related:
  - "[[slate-prealloc]]"
  - "[[temp-pool-keep]]"
  - "[[lock-range]]"
  - "[[upload-hash]]"
checked: 2026-12-16
---
## What it does

**Default since 2026-12-16 (0c790557, the user's decision):** the patch is `isEnabled="true"` under the name
"Landscape description buffer at its written size (CPU)" and shown on the launcher's Performance page.
`GOW3_HEIGHTFIELD_STRIDE=0 / 1` still forces it. 01.02 only; it applies on the Deck too and was not run there.

Eboot patch "Smaller landscape description buffer (experiment)" (patches/MediEvil.xml, 01.02 only, off by default).
`GOW3_HEIGHTFIELD_STRIDE=1` / `0` in extra-env.txt forces it (`graphics_options.heightfield_stride_environment`,
log line "Landscape description buffer: a tenth of its size").

The heightfield descriptions resource (g+0x5b67e68: format +0x28, stride +0x2c, capacity +0x30, RHI buffer +0x38,
shader view +0x40) is filled by `UploadHeightfieldDescriptions` (0x11be9e0; six callers in the distance-field
renderer). It collects 10 vectors of 16 bytes per landscape component in an array; when the array's Num exceeds
the capacity it sets capacity = Num x 5 / 4 (0x11bef50-0x11bef73) and recreates the buffer (0x117be00: size from
stride x capacity); then it locks the whole buffer (size from the RHI buffer, RHI slot +0x468) and copies
Num x 16 bytes. Capacity counts vectors, so with stride 10 the buffer is ten times what is written. The static
initialiser at 0x1203bd8 loads format 1 and stride 10 as `movabs rax, 0xa00000001` and stores them at +0x28; the
patch makes it `0x100000001`.

## Invariants

- The copy is Num x 16 bytes and capacity >= Num, so capacity x 1 x 16 bytes still holds it.
- The stride field is read in two places only (scan of every reference to the resource, 2026-12-16): the array
  reserve at 0x11bea24 (components x stride; the array grows by itself past that) and the creation function
  through resource +0x28. The other eleven reference sites read only the shader view (+0x40).
- Not read: the shaders. They index the buffer with their own constant; nothing found that passes the C++ stride
  to them.

## Interactions

- Same family as [[slate-prealloc]]: the game's write-lock allocates the whole buffer anew, so an over-sized
  buffer is committed, released and uploaded on every lock.

## Evidence

- Static: research-data/ghidra/pool/dec-10.txt, dec-11.txt; original bytes checked against out/eboot.elf.
- Run 2026-12-15 23:26 (owner table): 35,155 commits of 256 KiB from guest+0x11befc1 in 409 s.
- Run 2026-12-16 01:18 (dev exe 19:44, source 52f2d0a, 17 min 41 s: menu, map, the Graveyard and the Hilltop
  Mausoleum start to finish, part of Pumpkin Gorge; log line present, exit 0). The user: no issues seen.
  Audit 386,943 equal, 0 different, 0 dropped. Owner table (481 owners, nothing dropped): no commit from
  guest+0x11befc1 at all (35,155 of 256 KiB in the 409 s run before). Gameplay, not a held view: no pacing figure.

- Steam Deck 2026-12-16 (release AppImage 3e0153a, game 01.02, the user's Deck settings: 60 FPS limit, render scale
  70 %, frames queued 2): run 1 with the three pool fixes (log docs/data/deck-pool-fixes-1.log: UI buffer line, both
  eboot patches in the patch list, no fault / assertion line), run 2 with `GOW3_UPLOAD_HASH=1` added
  (docs/data/deck-pool-fixes-hash-1.log). The user: "Everything looks like it worked"; the Deck "performs fairly
  well right now" and gets targeted patches later. Release build: no audit, no frame figures.

## History and pitfalls

- If it is wrong, expect broken distance-field shadows or ambient occlusion on terrain.
