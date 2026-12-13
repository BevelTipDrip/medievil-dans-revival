Part of [study-fork-spacepepperoni](../study-fork-spacepepperoni.md) · section 05

## 4. Button prompts (`caa9708`)

### 4.1 How theirs works [code: `scripts/button_prompts.py`, `scripts/ue4_override.py` `apply`]

- At every start (cached per style and per pak size and mtime in `out/`), `prompt_files(game, style)` reads textures
  from the player's own paks:
  - the tutorial bone prompts `UI/Textures/ButtonPrompts/PS4_{Cross,Circle,Square,Triangle}` (DXT5),
    `PS4_Options`, `PS4_Touch_Pad`, `PS4_L1/R1/L2/R2` (Xbox only);
  - `HUD_PS4Button_Triangle`;
  - the top 80 rows of `UI/Sprites/HUD/InventoryButtonAtlas` (BGRA).
- Each picture is redrawn in code:
  - **Face buttons**: the coloured PS symbol (high saturation) is masked, filled in from its surroundings (repeated
    blur) and replaced by a letter: Xbox A / B / X / Y in their colours with a dark outline, or the Deck's white
    letters, on a dark disc inside the parchment rim for the bone prompts.
  - **Options and touchpad**: Options becomes ☰ with "MENU", the touchpad becomes ⧉ (View).
  - **Shoulders** (Xbox only): L1 / R1 / L2 / R2 become LB / RB / LT / RT.
- The font is DejaVu Sans Bold from the system (or Pillow's default font).
- Tiling is the same rule as study-glyphs.md 2.1: 8x8-element tiles in rows, Morton order inside, padded to 8. Their
  `detile` / `retile` match our `tile_1d`.
- DXT5 is written with Pillow's DDS encoder (`pixel_format='DXT5'`, Pillow 11.2+ [inferred: our 10.4 cannot encode
  BC3]).
- The repainted `.uasset` / `.uexp` pairs go into the override pak beside the other edits.
- Choice: the launcher's "Button pictures" (PlayStation / Xbox / Steam Deck) sets `GOW3_BUTTON_PROMPTS`. Deck mode
  switches to the Deck style unless the player chose Xbox.

### 4.2 Compared with our plan (study-glyphs.md)

| | Theirs | Our plan |
|---|---|---|
| Art | Repainted from the game's own PS art at run time: the steel and parchment rims stay, letters are font-drawn. Nothing shipped, nothing from Microsoft or Valve | CC0 pack (juliocacko, "Default" for Xbox, retro for keyboard), scaled into the cells |
| Coverage | 4 face cells, Options, touchpad and (Xbox) 4 shoulder cells of the atlas, plus 4 face bone prompts, Options and touchpad bone prompts, 4 shoulder bone prompts, `HUD_PS4Button_Triangle` | All 16 atlas cells (d-pad, sticks too), `L1_Active` / `R1_Active` / `Options_Active` (bestiary, inventory and options pages), the 3 bone prompts the game uses, optionally the controller picture and the "L3" label |
| Gaps in theirs | `L1_Active`, `R1_Active`, `Options_Active` untouched: the inventory and bestiary tabs keep PS art. Of the bone textures they edit, only `PS4_Cross` and `PS4_Triangle` are referenced (study-glyphs.md 1.3: `PS4_R1` plus those two; Circle, Square, Options, Touch_Pad, L1/L2/R2 and `HUD_PS4Button_Triangle` are named by no asset header), so most of those edits are inert. The Modern layout's `PS4_R1` prompt keeps "R1" in Xbox style | — |
| Keyboard | None | Keyboard key caps (G4) |
| Remaps | Ignored | Remap-aware cells (a+) |
| Format handling | Finds `PF_` and reads size and offset relative to it; only the first mip | Full `.uexp` layout (study-glyphs.md 2.1), same restriction (same size and format) |

**What we can reuse:**
- the cooking pipeline:
  - `parse()` (needs a stricter check on our side);
  - `detile` / `retile`;
  - `load_texture` / `store_texture` with Pillow's DXT5 writer, which removes our "needs a BC3 encoder" step if we
    raise Pillow to 11.2+;
  - `prompt_files`' cache keyed by pak size and mtime;
- the `read_entry` refactor of `ue4_override.read_file`;
- the integration point in `apply`;
- their repaint method as a **zero-art fallback** for any cell the pack lacks.

Licensing: their code is GPL-2.0-or-later (credit `caa9708`). The images are generated on the player's machine from
the player's game. DejaVu fonts are under the Bitstream Vera licence (permissive) and come from the system, not
shipped. No third-party art was taken. Our plan's CC0 pack stays the art source.
