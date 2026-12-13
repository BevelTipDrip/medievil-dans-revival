Part of [study-forks-survey](../study-forks-survey.md) · section 10

## 9. Worth porting: shortlist

One commit on `lab` (or `deck-lab`) per row, with the fork author and hash in the message, and one launch with the
user's go per test.

| # | Port | From | Branch | Effort | Risk | Test |
|---|---|---|---|---|---|---|
| 1 | AvPlayer `Kernel::Thread` rewrite | dvilelaf `42b2afb` (PR #68) | `lab`, then `deck-lab` | S (one header) | L-M (thread lifetime; a mistake hangs movie ends) | PC: logo, intro, finish a level (exit movie), world map, restart level; the "HLE thread: join failed" line should be gone. Deck: five level ends |
| 2 | Curve injection compiled synchronously | Porticus `40d105e` (PR #52) | both | S (~15 lines) | L (two programs compile synchronously at level load) | Clear the pipeline cache, load the crypt: torch on the right wall has a flame. Compare compile ms at that load |
| 3 | Deck preset checks: the Asylum with our AO 2 / SSR 1; view distance 1 (`fbef777`); sun shadows 2048 + filter 3 (`b136400`) | spacepepperoni | `deck-lab` | S (live options, no build) | L (GPU cost at our 60 target; they held 30) | Deck, one live switch per check: the Asylum and the lava room; the Sleeping Village walls and barrels; Pumpkin Gorge sun shadows while walking |
| 4 | Credit lines for D1/D2/D4/D5 | Porticus PR #57 | `deck-lab` | S (docs / a note; no history rewrite) | none | — |
| 5 | Pad hotplug hints | Porticus `ffa6a72` (hotplug part only) | both | S | L | PC: start without a pad, plug it in, play; then unplug and replug |
| 6 | UE4 frame map + `ue4_motion.comp` + TAAU hook, debug view first | Porticus `82cb58e` (`vk_neural_render`'s Prepare / `ue4_motion.comp` only) | `lab` | M | M (hook on the TAAU dispatch in our reworked rasterizer; live render scale switches between the two TAAU hashes) | M1/M2 of plan-ue4-motion-vectors: `GOW3_NR_DEBUG`-style motion view; the user sees static walls ~0 and moving enemies coloured |
| 7 | FSR 3.1 / FSR 4 replacing the TAAU output | Porticus `82cb58e` | `lab` | M | M (NVIDIA never tested; the TAAU still runs) | Same scale, TAAU vs FSR 3 vs FSR 4 screenshots and GPU ms |
| 8 | FSR 3.1.6 frame generation + HUD compose + fsr-vulkan patches 0003/0004 | Porticus `82cb58e`, `9620962` | `lab` | L | H (our present path, Reflex and tick = cap differ from 1.3.7; 12.5k-line SPIR-V patch) | plan-fsr-frame-generation F0-F3 |
| 9 | Trophies | Porticus `f1b1f54` | both | M (1.7k lines, overlay + launcher) | L for the game, M for content (check the text sources) | Unlock one trophy; list; reset |
| 10 | AppImage: host sound / udev libraries, launcher Tk libraries, smoke test | TheRhysWyrill `507265e` | `deck-lab` | S-M | L | Only if Linux builds are published |

Not to take:
- FSR 1 removal (`d3a3e45`);
- the Xbox glyph strip (#31): game-art provenance and the readback cost;
- the `t.MaxFPS` runtime poll: we have a pak edit;
- the region-cache and free-index parts of PR #57: we have R1 and R3;
- spacepepperoni's `0ddcabc`: take #68 instead.
