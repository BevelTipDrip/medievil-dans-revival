Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 13

## V3. Effects: wrong blending, misplaced, missing at an angle (the user, 2026-10-31, play session on `3cea271`)

**Resolved 2026-11-01 ([plan-0102.md](../plan-0102.md) T-0102-2 to T-0102-6):** the slow torch and the crypt ember came
from the single GPU particle pass (`r.GPUParticle.FixDeltaSeconds=0`, now off by default); the particles missing at an
angle are the game's own culling of GPU emitters without fixed bounds (also on a PS4), fixed by the "GPU particle
bounds" eboot patch (verified by the user). HZB, the live switches and the effects resolution were not the cause.

A few hours across ~6 levels, no leaks (3-4 GB system RAM). Three effect issues, not reproduced yet:
- **V3a** transparent effects blended wrong in some scenes (seen in a cutscene).
- **V3b** an effect drawn where none was expected (swapped, or an artefact); not retried in the same place.
- **V3c** particles missing unless seen head on.

Suspects (the switch that removes each, live = in-game menu without restart):

| Suspect | Fits | Switch |
|---|---|---|
| Effects resolution 75% (UE4 separate translucency at 75%: its depth test and soft-particle fade use a downsampled scene depth, which rejects effects near surfaces at grazing angles; upsampled composite) | a, c | Effects resolution 100, live |
| Ring reuse (a range bound again in one command buffer gets its first copy: stale constants would move or hide effects) | b, c, a | Constant ring reuse, live |
| Lean barriers (soft particles sample depth in place; the T-F risk: missing / flickering effects) | a, c | Fewer render pass breaks, restart |
| Texture set memo (a remembered binding served after the texture changed) | b, a | Texture set memo, restart |
| Sampler memo / bulk descriptors | b | Cheaper draw binding, live |
| HZB occlusion (effect bounds read hidden) | c | HZB occlusion culling, restart |

Plan: the user flips the live ones while an issue is on screen (effects resolution first, then ring reuse, then
cheaper binding); if none changes it, the restart ones one launch each at the same spot. Then a RenderDoc capture of
the spot.
