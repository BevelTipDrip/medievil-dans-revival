Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 14

## Tests (one change per launch, the user's go each time)

| Test | Change from run 1 | Answers |
|---|---|---|
| T-I1a | `render_resolution=native` | I1 cause (live r.SetRes); also map GPU load at native output |
| T-I2a | run 1 settings + `GOW3_SAMPLE_FILE=<research-data\samples\run>` + same route | Where stage B's time goes (symbolize with `scripts/symbolize_samples.py`) |
| T-I2b | + `GOW3_TEXTURE_HELPER=1` | Does parallel texture binding move stage B busy / FPS on this game |

Then, by what T-I2a shows: plan-gpu-threading.md T1 (host-copy waits), parallel recording (T7), or a stage-B-specific
fix. Each as its own stage with before/after numbers on the same route.

**Live toggle test (2026-10-18 19:30-19:40, launched by Claude with the user's go; log `data/t-v1-toggles.log`),
Dan at the torch with the box visible:** A draw preparation off (12288), B render-state memo off (1<<44), C two-stage
draw pipeline off (1<<37), E all general optimizations off (bits 0-19 and 32-46 = 140733194436607): **the box stays in
every case.** Not caused by the port's optimizations.

**Corrected reading of eid 4727 / 4578:** the same 445 vertices at 0x20598E8000 in both captures (static data, not
stale memory); dimensions and 4 cm posts fit the iron fence's real 3D bars, drawn depth-only (an opaque caster needs
no pixel shader). It sits right at the torch (depth down to 0.04), so its bars smear into a wide streaky shape in the
512² map; the lighter lines in it are the gaps. The inputs look legitimate, so the projection shader decides "fully
shadowed" inside the box where the fence should give stripes. Next: RenderDoc shader debugging of eid 6479 at
(3360,1512) in `v1-shadow_frame24679.rdc`: the shadow-map coordinate it computes, the sampled depths, the receiver
depth and the comparison (scale / offset, tiling, bias or compare direction).

**Cause found (2026-10-18, RenderDoc, no launch):** the user noted the shadows are in the wrong place (the fence's
stripes are right, but size / shape / position follow Dan; the torch is in front of the fence). The atlas is fine
(sword shadow in rows 4-238, fence in 246-440, own viewports / scissors); both projection passes (6479, 6507) use the
same shadow matrix and 512² size. The projection is limited to a shadow volume by stencil: 6465 draws the volume (front
faces increment, back faces decrement, depth test on), 6479 projects where stencil != 0 (masks 0xff, from the guest)
and zeroes it. **At the box pixel the stencil is already 0x80 before the volume** (set by the base pass's ground mesh,
eid 5227) and nothing clears it, so every such pixel inside the box passes. UE4 clears the stencil with a compute fill
of the depth buffer's **separate stencil plane** (GCN): eid 5985 (shader 307, 32640 x 64 x 4 bytes) and eid 3778 write
0x7F8000 bytes at 0x2018800000, a 3840x2160 8-bit plane. The texture cache's D32S8 image covers the depth plane
(0x201a000000) only, so those writes never reached the image's stencil.

**Fix V4** (toggle bit 59 `StencilPlaneWrites` restores the old path): each depth bind records its stencil plane
(address, bytes); a compute dispatch writing (nearly) a whole known plane marks it; the next bind of that depth buffer
copies the plane (GPU-current, `ObtainBufferForImage`) into the image's stencil aspect (`Runtime::CopyBufferToStencil`).
Exact for uniform fills (clears); other contents would need detiling (logged: "Stencil plane ... rewritten by a
shader", first 4). Test T-V4: Dan at the torch; live A/B with bit 59.

**T-V4 (2026-10-18 20:15-20:30, build `769de12`, log `data/t-v4-stencil.log`):** the box is gone with V4 and comes back
with bit 59 set (live A/B twice). The user: the always-complete shadow of Dan is the global light's and is never
affected; the dynamic shadows (torches) are, and with V4 they were missing as well. The copies reported the plane at
the depth address: the first check counted any larger buffer spanning the plane.
**T-V4b (2026-10-18 20:45-20:55, build `423efc7`, log `data/t-v4b-stencil.log`):** a rewrite must start at the plane and
be within 1/16 of its size. Menu: depth 0x2018000000, stencil plane 0x201a000000 (directly after the 32 MB depth plane,
format 1), each copy after a fill of exactly that plane (shader 0x6846b3858ae55a9e); plane-sized writes elsewhere:
0x201e800000 (shader 0x19d3f95ae106783d). The 24-line log limit ran out in the menu. In game: the box is gone, but
there are no dynamic torch shadows either. Next: RenderDoc capture with V4 on at the torch (stencil at the box
pixel before / after the volume pass, the projection's output inside and outside the shadow).

**T-V4 RenderDoc (2026-10-18 20:57, build `423efc7`, V4 on; `v4-shadow_frame14784.rdc`, `_frame17750.rdc`): V4 is
correct; V1 fixed.** The shadow mask (R8G8B8A8 4K at 0x2036000000) is cleared once (eid 5044), written by 23 shadow
projections and read by **one** draw, eid 5703, a 3-index full-screen pass: the **directional (moon) light**, the
user's "global light". No torch light reads a shadow mask: the torches are unshadowed point lights. With V4 the mask
holds a clean silhouette of Dan, his sword and grass cast away from the moon (1.9% of the screen shadowed, no box).
The old capture (`v1-shadow_frame24679.rdc`) has the same structure (clear 6085, 23 projections, one full-screen reader
6743): **the "torch shadows" were the moon's per-object shadows (Dan, sword, and the static casters near him such as
the fence) leaking out of their stencil volumes** over the ground near Dan, hence their wrong place and their tie to
him. The user's "dynamic torch shadows missing with V4" is the leak gone; nothing else was drawn.
