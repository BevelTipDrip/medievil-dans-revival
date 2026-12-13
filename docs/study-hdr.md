# HDR: what the port and the game have, and what exposing it takes (research, 2026-11-17, no launch)

Parent: [plan-work-queue.md](plan-work-queue.md) "HDR output". The user (2026-11-17): the port has an HDR checkbox;
check statically what it does; UE4 has HDR support with many knobs, expose them all. Two read-only research agents
(the port's path and the game's request; the engine's variables). Tags: **[V]** verified in code, files or disassembly,
**[I]** inferred (UE 4.21 knowledge or not yet run). Game addresses are the 01.02 eboot (`out/eboot.elf` / `out/boot.bin`)
unless marked; cvar objects are mapped for 01.00 too. Agent scratch (not kept): `scratchpad/hdr/` (cvar scan
`regs2.py`, `regs0100.txt`, `regs0102.txt`, `sites.txt`, the 01.02 pak inis in `cfg0102/`, `kd.py` Kismet dump),
`scratchpad/sfo.py`, `xref.py`, `dis.py`.

> Written as a log: later sections can overturn earlier ones; cards (patches/) and issue records (issues/) are canonical.

## Sections

One file per section, in the original order. Date = the last commit that changed the section's lines (`git log -1 -L`), before the split of 2026-12-13.

- 01 · [Summary](study-hdr/study-hdr-01-summary.md) · 2026-11-17
- 02 · [The checkbox path today \[V\]](study-hdr/study-hdr-02-the-checkbox-path-today.md) · 2026-11-17
- 03 · [Engine variables (both builds register the same set) \[V\]](study-hdr/study-hdr-03-engine-variables.md) · 2026-11-17
- 04 · [How the port can set them](study-hdr/study-hdr-04-how-the-port-can-set.md) · 2026-11-17
- 05 · [Two routes](study-hdr/study-hdr-05-two-routes.md) · 2026-11-17
- 06 · [Runs (2026-11-17, release build of the uncommitted step 1 + 2 code, 4K, Windows HDR on)](study-hdr/study-hdr-06-runs.md) · 2026-11-22
- 07 · [RenoDX's Unreal Engine approach (research agent, 2026-11-17; MIT licence)](study-hdr/study-hdr-07-renodxs-unreal-engine-approach.md) · 2026-11-22
- 08 · [Open questions (each needs a run with the user's go)](study-hdr/study-hdr-08-open-questions.md) · 2026-11-17
