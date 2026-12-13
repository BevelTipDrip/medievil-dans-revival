Part of [fix-inventory](../fix-inventory.md) · section 01

## For other ports: how to read this

**Lineage.** shadPS4's video core -> the Bloodborne PC port (deadinside28, `C:\Users\Ty\MediEvil\bloodborne_pc`) -> the
God of War III PC port -> the MediEvil PS4 port (bc160201983, `upstream`) -> this branch (`lab`). Ports with the same
lineage share `gpu/shadps4/` (PM4 decode = stage A, draw recording = stage B, the Vulkan recorder, buffer and texture
caches), `gpu/shim/` (toggles, settings, overlay) and the HLE runtime in `src/`, so most commits below apply with
little change. MediEvil is UE 4.21; everything was measured on one machine (RTX 4090 + Ryzen 7 7800X3D, Windows,
NVIDIA driver, mostly 4K native), so AMD / Intel GPUs and Linux are untested unless said.

**Classes.**
- **G (general):** shadPS4 video core or loader / runtime code that does not rely on MediEvil's behaviour.
- **C (conditional):** general code, but it relies on an assumption that held for MediEvil (named in the row). Check
  the assumption in your game before turning it on by default.
- **M (MediEvil-specific):** UE4 config in the override pak, eboot patches, hooks into the game's code, tuned sizes.
  The idea may transfer to another UE4 game; the code and addresses do not.

**Origin.** "ours" unless the row names the Bloodborne port, upstream MediEvil (bc160201983), the Uncharted port
(through upstream) or shadPS4. Bloodborne code is GPL-2.0-or-later like this port: keep its headers and name its
commit (patches-and-pr-proposal.md section 3). Novelty was checked on 2026-10-20 against the commit messages and the
Bloodborne source (its rwlock registry walks a list, its address-space hint is a different mechanism, its dirty
registers are scanned bit by bit, it has no kept pool views, stencil-plane copy, undefined-target or volume-view code);
later "ours" rows rest on the commit messages and the docs.

**Evidence.** A test ID (find it in the docs above) with the numbers the docs record; "the user" = confirmed by the
user in game. Numbers are the docs' own; a value marked (unverified) was not measured.

**Switches.** Almost every fix has one, so you can A/B it in your port:
- Environment variables `GOW3_*` (`=0` turns a default-on fix off unless said).
- `medievil.ini` keys: the launcher's Performance patches (`perf_*`, `scripts/graphics_options.py` `PERF_SWITCHES`
  turns `perf_*=0` into the variables), presentation keys (`present_*`, `PRESENT_DEFAULTS`), graphics keys.
- The live toggle file (`GOW3_TOGGLE_FILE=<path>`, re-read every 250 ms, `src/runtime_memory.c`): a decimal mask, a
  set bit switches that fix **off**; bits 32+ are `Gow3Toggle` in `gpu/shim/gow3_toggles.h`. An optional second number
  is `Gow3Toggle2` (bulk descriptor copy 1, sampler memo 2, ring reuse 4, U2 direct arena writes 8, end-of-pipe
  semaphore poll interval 16: study-stage-b-per-draw.md C1; recorder lean mode 32, on at <= 8 threads:
  impl-deck-cpu-bundle.md). Bit 31 has two meanings (narrow image
  stages and the M1 pool views): writing 2147483648 switches both off.
- `research/tools/toggle-ab.ps1` flips a bit every 20 s in one launch; `toggle_ab_sections.py` /
  `flip_toggle_ab.py` split the frames by state. Same-launch A/B is how N-30 to N-32 were measured.

**Paths** are under `gpu/shadps4/` unless they start with `src/`, `gpu/shim/`, `scripts/`, `patches/`, `run.py` or
`launcher/`. **Judge smoothness only from runs without the diagnostics** (`GOW3_SLOW_FRAMES`, `GOW3_SECTIONS`,
`GOW3_PERF_DIAG`, the flip trace): they changed timing in N-8, N-23 and N-32.
