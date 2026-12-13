Part of [study-forks-survey](../study-forks-survey.md) · section 09

## 8. spacepepperoni's merged PRs, reviewed one by one

The fork has 8 merged PRs (#1-#6, #8, #9; #7 is an issue). It sent no PR to upstream. Each PR was read with its
commits (`gh pr view`, `git show`), and its symptom was checked against our docs and code.

Their base is upstream 1.3.8 (`424f3ea`), the same release `lab` merged (`e308c4c`). So their base is **not older
than ours in version**. It lacks ~370 `lab` commits, including several renderer fixes for the same symptoms (8.2).

Their test machines:
- "pyro": a Steam Deck LCD APU [msg];
- "medic": not identified;
- the user's Steam Deck OLED.

Verdict keys:
- **sound**: correct fix, cause addressed;
- **workaround**: hides a cause;
- **harmful on ours**: would make our build worse;
- **n/a**: not applicable to us.

Column (c) asks whether the change is tied to their 30 FPS target.

### 8.1 Per PR

**PR #1 `linux-steamdeck` (2026-10-27, 4 commits: `cc2e434`, `9d7fe24`, `1803166`, `2eddec6`)**
- (a) **Changes**: AppImage CI (Debian 13), a `sync-upstream` workflow, a Linux launcher (self-update, Add to Steam,
  Steam Deck mode: fullscreen, 720p native, Low, 60/30 FPS, locked settings), `install.sh`.
- (b) **Fixes**: no visual effect.
- (c) **30 FPS**: Deck mode offers 30 FPS; the default became 30 in PR #2.
- (d) **Our approach**: our "Deck Optimized" preset with Deck detection (`aec4e33`) targets a flat 60. We build
  through `deck.sh` / the AppImage, with no self-updater.
- (e) **Verdict**:
  - packaging: n/a (only if we publish Linux builds);
  - Add to Steam and the Deck-mode mechanism: sound (study 1.1);
  - updater and sync workflow: n/a.

**PR #2 `steam-deck-wayland` (2026-10-30, 87 commits).** Everything from 1.3.7-linux.5 to 1.3.8. The study's tables
1.1-1.5 rate each commit. Here it is grouped by the effect each commit claims to fix:

| Theme (commits) | (a) what / why | (b) effect; broken in ours? | (c) 30 FPS? | (d) ours | (e) verdict |
|---|---|---|---|---|---|
| Libwayland on the host (`22d6f92`) | No Vulkan driver loaded on SteamOS | Startup failure; we hit it too | no | **have** (`8072f54`) | sound |
| Deck mode 30 FPS, 720p scene in 1080p output (`c6cc0b0`, `2e0c6c2`) | Deck "does not hold 60" (upstream #16, #21). At 720p output, upstream's live `r.SetRes` showed the 1080p loading screens cropped | Cropped loading screens: an upstream live-`r.SetRes` artefact. We boot at the output size (eboot boot-rect patch), a different path; no cropping is recorded in our docs, and it was not looked for [inferred] | **yes** | 60 cap at 80% of 1280x720 output | Their target, n/a. The crop is a workaround for upstream's path |
| Steady game clock (`cfc9b39`) | `bUseFixedFrameRate` at the Deck rate: "a slow frame moved everything by the whole delay at once" (the title pan jumped, a spider popped in) | Symptom of frame-time spikes. Ours removes spikes (stage B, pacing, tick = cap) | **yes**: hides slow frames by slowing the game | none | **workaround**; harmful on ours (game speed drops under load) |
| 60 Hz physics substeps (`4519594`, off in `50ee1fa`) | The wisp zigzagged under the fixed 30 FPS clock | Self-caused: only with their fixed clock | **yes** | — | n/a (they turned it off) |
| Movies stepped to 60 under a 30 cap, early frames, catch-up, audio lead (`6503421` … `ba89450`, `934abc4`, `a7be15f`, `3f9c739`) | 30 FPS movies beat against the 30 cap; sound ~1 s behind | Stutter at a cap at or below the movie rate; sound lag reported on the Deck | **yes** (step); the sound lead is not | our decode pacing (`GOW3_DECODE_PACING`, impl-decode-pacing.md); our Deck runs at 60 | Step: sound for caps < 60, n/a at our 60. Audio lead: unverified on ours (study item 11) |
| Audio 8 channels + surround fold (`58a7e18`, `03209a3`, `401762b`) | "Doubled, hollow" effects on headphones | Not reported on ours; [study-wwise-stereo-mix.md](../study-wwise-stereo-mix.md): with 2 reported, Wwise mixes stereo itself | no | report 2 | **harmful on ours** (makes Wwise mix 7.1: CPU on the Deck) |
| Audio NaN guard (`371f153`), never 0 channels (`e88bf70`), wake movie threads before join (`0deb475`), join lock (`0ddcabc`) | Silence after setting an enemy on fire; SIGFPE after a level; hang on the world map | Not seen on ours, but the code paths are the same [code] | no | none (PR #68 is the better join fix, section 4) | sound (`0ddcabc` superseded by #68) |
| GPU-thread waits (`6ef7566`, `d82d86c`, `a08d0b0`, `094b727`, `81442ce`) | Deck CPU time in drains and host-copy waits | Performance only | no | **have** E1, W2, drain sleep, label waits (`ea8f4c1`, `c4a0147`); compute queues not yet | sound |
| Mapped arenas + deferred merges (`c7ebc03`, `7401069`, `2488a68`, `81c7289`, `f9a74de`, `05682ea`, `2ff4265`, `433cd1a`) | Download waits (18-19 FPS in the Mausoleum). `433cd1a`: "the old copy-back wrote a 512 KiB window of older GPU data over bytes the CPU had rewritten (wrong light colours in the Hilltop Mausoleum)" | Two causes. **Upstream's base data path** (the 512 KiB copy-back), which `lab` replaced with page-only downloads (N-13), precise writes (D2) and twins (keep the CPU's bytes). And **their own experiments** (the default flipped four times in a day; "stale GPU data: white, pink and washed-out lighting"; a hang; an illegal shader instruction). The Mausoleum is not recorded as tested on ours | no | D2, D3, twins, N-13 | Final state: plausible, but high-risk. **Harmful on ours** as a replacement for D2/D3/twins (study item 14) |
| File reads invalidate their range (`5892ff9`, reverted `cc9e5b4`) | "Random colours per run" | Self-diagnosed stale level data; reverted with no reason | no | — | n/a |
| Volumes as 2D arrays with `image2DViewOf3D` (`717338d`) | ~37 MB of copies a frame on SteamOS RADV (no `sampler2DViewOf3D`) | Performance, RADV-specific | no | **have** V3 for render targets | sound; partly have |
| Bigger ring and stream buffer (`d0884ba`) | Pumpkin Gorge filled 64 MiB: ~72% of the GPU thread in an ioctl | Performance | no | ring 96 MiB + ring reuse | unclear (study item 6) |
| Low-preset values (`f6a90fe` fog on with a coarse grid; `4519594` / `56496d5` local-light threshold 0.1, then back to 0.15; `433cd1a` tiled deferred off) | Fog off: floors glowed pink, the Mausoleum washed out. Threshold 0.1: "a level turned bright pink". Tiled deferred: 21-23 to 30 FPS | Fog: an effect of **upstream's `low`** (`r.VolumetricFog=0`), never used on the PC; our Deck preset turns fog on [code]. Threshold 0.1: **self-caused**, reverted | indirectly: Low was chosen to hold 30 | our Deck preset: fog on, threshold 0.15 (upstream's) | fog: sound for Low; threshold: n/a |
| Lean barriers (a) and (b) (`64454ab`, reverted (b) `ec81d34`); depth stays writable (`8d6bf40`, reverted `ba0d35f`) | Pass breaks; (b) "hung the render thread on pyro" | — | no | **have** (a) and (b), on | (a) sound. (b) is our open Deck risk: `GOW3_DEPTH_SAMPLE_IN_PLACE=0` is the test |
| Porticus's runtime six + curve injection (`029ee2a` … `45390a5`, `c758207`; reverted, then reapplied except `c758207`) | See sections 2.2 and 3 | — | no | D1/D2/D4/D5 on `deck-lab` | sound |
| Launcher hides unsafe options (`55086ba`, `335ffcb`) | Settings that broke things for players are hidden and reset before every start | — | no | we keep switches for A/B | n/a for us |

**PR #3 `stencil-draw-clear` (2026-10-30, `59387dc`, `aea2165`, `e87679c`).** Reverted on their main, then re-applied
in PR #4.
- **Stencil clear by draw:**
  - (a) A GNM clear with `STENCIL_CLEAR_ENABLE` is a draw. It now writes the clear value only into the pixels it
    covers (stencil always / replace, mask 0xff), and the depth/stencil buffer is attached even when the game's
    stencil test is off. The port had made it a render-pass load clear of the whole buffer, and dropped clears
    without an attachment.
  - (b) Shadows cut along straight edges and flickering black shapes in Pumpkin Gorge (upstream #40). The square
    edges came from their own first version (`2cfb243`, the "b46" scissor clear), which `59387dc` replaced.
  - Ours: the same whole-buffer clear as upstream (`vk_rasterizer.cpp:3228`, `:3332-3334`) [code].
  - Our "box shadows" (V1) had a different cause, which we fixed: UE4 clears the stencil with a **compute fill of
    GCN's separate stencil plane**, which never reached the image. V4 (`769de12`, `423efc7`) copies the plane
    (patches-and-pr-proposal.md V4, RenderDoc-checked).
  - **The fork has no V4** [code: no `CopyBufferToStencil` in their tree]. It has only the Uncharted "stencil proxy"
    check.
  - Pumpkin Gorge is not recorded as tested on ours.
  - (c) Not tied to 30 FPS.
  - (d) We fixed where the stencil data comes from (V4); they fixed how clear draws are applied. Both can be true.
  - (e) **Sound in principle**: it matches the GNM semantics as they describe them; we did not check the register
    meaning against AMD docs here. But it is unproven as the cause of the boxes, because their build lacks V4. Port
    it only behind its switch and A/B it on top of V4.
- **Frame-wait serving (`aea2165`):**
  - (a) While the GPU thread waits for the GPU, it serves guest write faults and readbacks from a separate queue
    taken first.
  - (b) Game threads stuck 20-49 ms a frame in Pumpkin Gorge on the Deck (19-28 FPS) [msg].
  - (c) Indirectly: a GPU-bound Deck.
  - (d) We cut the faults and waits instead: D2, twins, W2, early frame EOP.
  - (e) **Harmful**: it reorders data against queued commands. It caused the pink Mausoleum (fixed by their own
    PR #8). Now opt-in.

**PR #4 `release-halloween` (2026-10-31, 6 commits)**
- **Stencil clear (re-apply of PR #3)**: as above.
- **`b136400`, Deck Low preset sun shadows at 2048 px and filtered (`r.ShadowQuality=3`):**
  - (a)-(b) Shadows "jump while the camera follows Dan" in Pumpkin Gorge at Low's 1024 unfiltered sun maps.
  - Not broken on the PC (console and up use 2048+ / filter 3+).
  - Our Deck preset: Low's sun cascade size (1024) with `shadow_quality=1` → probably the same jumping [inferred].
  - (c) Indirectly: Low was chosen for 30.
  - (e) **Sound** for a Low preset (quality vs GPU).
- **`05bda5c`, preshadows off in every preset ("a dark square around Dan that came and went with his idle animation"):**
  - (b) This matches our V1/V4 symptom closely: the per-object shadow projections "darkened their whole box", fixed
    on our PC with V4. Our PC runs preshadows **on** (default, live switch N-25) with no box since V4 [doc:
    patches-and-pr-proposal.md V4]. Our Deck preset turns them off for draw count, not for a box.
  - (c) No.
  - (e) **Workaround that hides a cause** (most likely the missing V4) [inferred, strong].
- **`e8fa1ad`, depth clears by draw, made opt-in in `05bda5c`:**
  - (b) It was aimed at the same square, which "turned out to be the preshadows".
  - (e) Unproven: opt-in only, as the study said.
- **`37aec40`, Gaming Mode update prompt**: n/a.

**PR #5 `steam-art` (2026-10-31, `57fec3d`)**
- (a) Steam library art from SteamGridDB and the game's `pic0.png`.
- (b), (c) None.
- (e) Sound, if we ship Add to Steam.

**PR #6 `skinning-fix` (2026-11-02, 8 commits)**
- **`6dcb901`, `r.SkinCache.Mode=0`, `r.MorphTarget.Mode=0` in every preset:**
  - (b) "A long white spike on Dan's silver shield" on the Deck.
  - `b182492` withdraws half the evidence: "the Enchanted Earth plank was the original game's" (their first diagnosis
    blamed a feature of the original).
  - Not in our docs or the upstream issues. Unknown on our PC.
  - (c) No.
  - (d) We set neither cvar.
  - (e) **Workaround that hides a cause**: compute-written vertex buffers read as vertex input point to a port
    synchronisation bug, on RADV or on all GPUs. One PC check first (`GOW3_UE4_CVARS=r.SkinCache.Mode=0;...`, the
    shield after collecting it).
- **`5e7b0e5`, firefly: a 4-byte edit in `BP_Firefly`** (the Lerp alpha 0.4 `cdcccc3e` → 0):
  - (b) It jittered left and right "every frame" beside Dan.
  - The claimed cause is a per-frame turn not scaled by the frame time [msg]. That is a game Blueprint issue,
    present at any frame rate, possibly on the PS4 too. Not in our docs.
  - (c) Not specific to 30; frame-rate dependent.
  - (e) **Plausible, but it changes original behaviour.** We did not read the bytecode. Check on the PC at 120 FPS
    whether the jitter is there at all before taking it.
- **`fbef777`, Low view distance 0.7 → 1:**
  - (b) Walls and barrels vanish under the top-down camera in the Sleeping Village.
  - Upstream's `low` has 0.7; the PC presets don't. **Our Deck preset sets `view_distance=0.7`** → likely the same
    [inferred].
  - (c) Indirectly: Low for 30.
  - (e) **Sound**. Test it on our Deck preset.
- **`c409fcc`, `3ad9f59`, D-pad debounce**: reverted in the same PR (`7215678`, `46a26fc`). n/a.

**PR #8 `mausoleum-order` (2026-11-03, `4c63bf4`)**
- (a) Write faults and readbacks go back into the command queue in order unless frame-wait serving is on.
- (b) Random pink / washed-out Mausoleum lights (their issue #7, Deck and ROG Ally).
  - **Self-caused**: their own `aea2165` (PR #3, from build .77) made those commands jump the queue even with
    serving off.
  - Ours never reordered.
- (c) No.
- (e) **Sound** as a fix of their own regression. n/a for us.

**PR #9 `asylum-lighting` (2026-11-05, `ef5d3cf`)**
- (a) The Deck preset keeps AO (`-1`) and SSR (`3`).
- (b) Asylum rooms shiny and over-bright, the lava room lit like daylight. This is a consequence of **upstream's
  `low`** values (AO 0, SSR 0), not a port bug.
  - PC presets never use them.
  - Our Deck preset sets AO 2 / SSR 1 live [code]. Probably fine, untested in the Asylum.
- (c) Indirectly.
- (e) **Sound**. The Asylum lighting depends on SSR/AO being on.

### 8.2 Why they see broken effects that we do not

The evidence supports one explanation with three parts. In order of how many of their fixes each explains:

1. **Their Deck mode runs upstream's `low` preset, and the PC never does.**
   - Upstream's `low` (`scripts/ue4_override.py:229-235` at `424f3ea`) turns off AO, SSR and volumetric fog, and
     sets view distance 0.7, unfiltered 1024 sun shadows and a 0.15 local-light threshold.
   - MediEvil's lighting was authored with those on. With them off, the levels look wrong: pink floors, a washed-out
     Mausoleum, a daylight Asylum, missing props, jumping sun shadows.
   - That explains `f6a90fe`, `ef5d3cf`, `fbef777`, `b136400` and the local-light threshold back-and-forth.
   - This is tied to the 30 FPS target only in that Low was picked to hold 30 on the Deck.
   - Our PC uses console and up. Our Deck preset re-enables fog, AO and SSR through live options, but keeps view 0.7
     and Low's sun shadows.
2. **Their base lacks `lab`'s renderer and data-path fixes for the same symptoms.**
   - V4, the stencil plane copy, fixed our box shadows. Their "dark square around Dan" and black shapes are most
     likely that bug; they hid it with preshadows off and chased it through clear semantics.
   - D2 / twins / page-only downloads replace the upstream copy-back that `433cd1a` blames for the wrong Mausoleum
     light colours.
   - V3 replaces volume re-uploads.
   - Upstream #40 shows the same black boxes on a Windows Ally X with upstream's build, so this is not a Linux or
     RADV problem.
3. **Their own experiments broke things, and later PRs fixed them:**
   - frame-wait serving reordered commands (pink Mausoleum, PR #8);
   - mapped arenas / deferred merges: stale data (white / pink / washed out), a hang, an illegal instruction;
   - local-light threshold 0.1 (bright pink);
   - the scissor stencil clear (square edges);
   - fixed clock + physics substeps (wisp, dragons);
   - file-read invalidation (reverted).

   At least four of their "fixes" undo their own earlier changes.

What is **not** the explanation:
- **The 30 FPS rate itself.** It accounts only for pacing symptoms: movies against a 30 cap, the title pan jumping on
  slow frames, the wisp under the fixed clock. Those are not broken effects.
- **RADV differences.** They account for performance (`717338d`, the depth-layout hang) and possibly the skin-cache
  spike, but none of the colour or shadow reports.

**Caveat on "we don't see them":** our docs record PC and Deck tests in Dan's Crypt, the graveyard and a little of
the Scarecrow Fields and the Sleeping Village. **Pumpkin Gorge, the Hilltop Mausoleum, the Asylum, the Hall of Heroes
and the Enchanted Earth have no test record.**
- Three symptoms could be on our build and simply not looked for [inferred]:
  - the stencil-clear edges;
  - the shield spike;
  - the firefly jitter.
- Their issue #7's "purple reflections in the Hall of Heroes" is still open on their side.
- One PC pass through those five levels with screenshots would settle it. Each check is a game launch and needs the
  user's go.

**Answered (the user, 2026-11-05):** "I have played through a lot of the game on PC, and I am fairly confident those
glitches do not exist. I have played a few 3-4 hour sessions, including those levels, and acquiring those items."
So on the PC (`lab`, 4090) none of the three shows; the docs simply never recorded those sessions. Still open: the
Deck at the Deck preset's view distance 0.7 and Low sun shadows (the vanishing props and jumping shadows), which is
a settings question, not a renderer bug. The Deck's manual settings do apply (log `data/deck-perdraw-1.log`: `r.ViewDistanceScale 0.7`, `r.Shadow.Min/MaxResolution 256`, `r.Shadow.DistanceScale 0.6`, `CSM.MaxCascades 2`, set live at the menu), and the user has seen no pop-in or sun-shadow jumps on the Deck (2026-11-05; play so far mostly the graveyard). Not a planned check: if it shows, view distance 1 is a live change.
