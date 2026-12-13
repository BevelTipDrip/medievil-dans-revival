---
id: hdr-fog-contrast
kind: issue
title: "Volumetric fog flattens contrast (HDR and SDR): curve rows built; fog controls in the v2.4.2 queue"
state: done
opened: 2026-11-21
updated: 2026-12-13
aliases: []
cards:
  - "[[hdr-output]]"
docs:
  - study-hdr.md
  - study-fog.md
  - plan-queue-v2.4.2.md
---
## Now (2026-12-13)

Done: resolved (the user, 2026-12-13); the HDR work shipped in 2.5.0 (plan-hdr-final).

## Evidence

- Work queue row (history): "HDR (and SDR): volumetric fog flattens contrast"; screenshots 13.18.33 (HDR) and 13.21.21
  (SDR), the fog shot 13.17.49.

## Timeline

- 2026-11-21: reported; curve rows built (H39), fix built.
- 2026-11-22: fog controls researched (study-fog.md), moved to the v2.4.2 queue; plan-hdr-final drops the hdr branch's
  SDR-look curve.
- 2026-12-13 (the user): resolved (review item 4).
