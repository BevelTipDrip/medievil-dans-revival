Part of [study-forks-survey](../study-forks-survey.md) · section 07

## 6. nydal91: depth bias and shadow-flicker tests

Branch `depth-bias-shadow-tests`. The commit messages carry a Claude Co-Authored-By line.
- [`2f0c18b`](https://github.com/nydal91/medievil_2019_pc_port/commit/2f0c18b1f5587141d854c95c99c56e61a68cc88a):
  `VK_EXT_depth_bias_control` with float representation.
  - What it does: the game's fixed-point bias (Z16 units) goes in as an absolute depth, N × 2^-bits, instead of being
    rescaled to the D32S8 host format. `GOW3_DEPTH_BIAS_CONTROL=0` is the A/B switch. It also logs each depth / bias
    format pair (lock-free after 16).
  - Evidence: the message says **"Unproven"**. On an RX 6950 XT the level tested made no depth-bias draws, and the
    flicker stayed with `r.ShadowQuality=0` [msg].
  - Ours: **new**. Upstream's rescale is in `UpdateDepthStencilState`.
  - Value: low until a flicker is traced to a biased draw.
- `5a8b555`, `29bc18e`: a launcher "shadow test" with one UE4 change per start.
  - The tests: `r.ShadowQuality=0`, no cached whole-scene shadows, no point-light cubemap shadows, one CSM cascade,
    more bias, no contact shadows, no distance-field shadows / AO, `r.AllowDepthBoundsTest=0`, no SSAO, no SSR.
  - Why: a dark wedge on AMD/RADV that flickers even with shadows off [msg].
  - Ours: we have `diag_ao` / `diag_ssr` (`scripts/ue4_override.py:182-183`). The others are a ready list for
    upstream #40 (Deck / Ally X black boxes) on our Deck.
  - Tag: Deck.
