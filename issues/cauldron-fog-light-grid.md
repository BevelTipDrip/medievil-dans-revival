---
id: cauldron-fog-light-grid
kind: issue
title: "Forest cauldron fog below 100 % effects resolution: suspected the light-grid cause"
state: open
opened: 2026-11-10
updated: 2026-11-10
aliases: []
cards:
  - "[[light-grid-scale]]"
  - "[[effects-resolution]]"
docs:
  - study-light-grid-scale.md
---
## Now (2026-11-10)

Left open by the Dan's Crypt water fix (verified T-LG1, 2026-11-10): the forest level's cauldron fog is suspected of
the same cause (UE4's forward light grid read at an unscaled pixel position in downsampled separate translucency). Not
checked (card light-grid-scale).

## Evidence

- Work queue row (history): "Water refraction glitch in Dan's Crypt".

## Timeline

- 2026-11-10: the light-grid fix verified for the crypt water (T-LG1); the cauldron fog left open.
