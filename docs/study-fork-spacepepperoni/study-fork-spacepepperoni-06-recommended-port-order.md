Part of [study-fork-spacepepperoni](../study-fork-spacepepperoni.md) · section 06

## 5. Recommended port order (smallest risk first)

Each item is one commit on `lab`, with their hash (and the Uncharted hash where given) in the message, and one
launch with the user's go to test it.

| # | Port | Risk | Test |
|---|---|---|---|
| 0 | Proton tests P0, D1-D6 (no code) | none | Section 3.5 |
| 1 | `r.SkinCache.Mode=0`, `r.MorphTarget.Mode=0` (`6dcb901`): first as `GOW3_UE4_CVARS`, no build | L | PC: Dan's silver shield (white spike?) and the Enchanted Earth opening; FPS unchanged in a fight |
| 2 | Audio NaN guard (`371f153`) | L | PC: set enemies on fire for a minute; no "NaN" line on the PC means nothing changed (expected); sound keeps playing |
| 3 | AvPlayer: join lock (`0ddcabc`), wake before join (`0deb475`), 0-channel guard (`e88bf70`); compare with PR #68 first | L | PC: logo, intro, finish a level (exit movie), world map. The "HLE thread: join failed" line should be gone. Deck native later: five level ends without a hang |
| 4 | Firefly byte edit (`5e7b0e5`) | L | PC at 120 FPS: the firefly beside Dan, standing and after a jump; before and after |
| 5 | Copy threads through the backing view (`97f0ac9`, `CopySparseSerial` part only) | L-M | PC: `GOW3_SECTIONS` upload time per frame before and after, the intro cinematic's end, a level load |
| 6 | `ConstantRing` `RetireKnown` (`6ef7566` part 1); a Reserve-wait counter for the stream buffer | L | PC: N-32's lows unchanged; ring pressure lines. Deck: Pumpkin Gorge pressure line, for the size decision |
| 7 | VO label wait already met: no drain (`6ef7566` part 3), behind an env switch | L-M | PC: `GOW3_PERF_DIAG` drains per second by reason; flip trace unchanged; no tearing or half frames |
| 8 | `DrawPipe::Drain` sleep (`6ef7566` part 2), behind an env switch | M (missed wake-ups would stall) | PC: lows A/B in the heavy area (two launches); stage A drain cycles. Deck: CPU use |
| 9 | Compute queues (`d82d86c`): drains only where needed, compute `ReleaseMem` fences pipelined; first confirm CS-register snapshotting in `PostDraw` | M | PC: host-copy waits by site in `GOW3_PERF_DIAG`; visual check of particles, torches, lighting in two levels; `GOW3_ASC_DRAIN=all` / `GOW3_ASC_FENCE_PIPE=0` as the A/B |
| 10 | Stencil clears exact (`2cfb243`, `59387dc`) with `GOW3_STENCIL_CLEAR=load` as the old path | M | PC: Pumpkin Gorge, the Pumpkin King arena: shadow edges and the backdrop, both modes. Then torches and box shadows (V4). Deck: issue #40 flicker |
| 11 | Movie step to 60 under caps below 60 (`ba89450` final state), AvPlayer early, catch-up and audio lead (`934abc4`, `a7be15f`, `3f9c739`) | M | PC at a 30 cap: intro movie smooth, title cinematic still capped; lip sync in the intro at 120 FPS |
| 12 | Linux-only runtime: TLS model (`7800f32`), thread-id cache (`1232650`), pool mapping outside the lock + lock spin (`a3f4c1d`, `95e295e`), or our L2 | M | Deck native: `perf` share of `__tls_get_addr`, `gettid`, rwlock waits; graveyard FPS |
| 13 | Deck preset values (section 1.2), Deck mode, Add to Steam + art, `extra-env.txt`, AppImage host `libwayland` / `libgbm`, R4 / F10 marks, frame-stamped recording | L (launcher, scripts) | Deck: Game Mode start from the shortcut, settings locked and restored, marks in the log |
| 14 | Mapped arenas and deferred merges, or our U2 / U3 | H | Only if Deck runs show download waits; A/B with toggles in one launch |

Not to take: frame-wait serving, the waiting-queue reorder, game-side pacing, physics substeps, the depth layout
"stays writable" change, the D-pad debounce, `sync-upstream.yml`, the launcher's hidden and reset switches.
