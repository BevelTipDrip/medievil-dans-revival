---
id: hdr-fog-contrast
kind: issue
title: "Volumetric fog flattens contrast (HDR and SDR): curve rows built; fog controls in the v2.4.2 queue"
state: in progress
opened: 2026-11-21
updated: 2026-11-22
aliases: []
cards:
  - "[[hdr-output]]"
docs:
  - study-hdr.md
  - study-fog.md
  - plan-queue-v2.4.2.md
---
## Now (2026-11-22)

The user (2026-11-21): "technically correct, but looks wrong": the fog lowers contrast and lifts the scene in SDR too;
HDR at a higher game brightness makes it stand out. The user: more about our curve (keep the night look, spend the
headroom on lit areas / speculars / fire); curve study and three live rows (Highlights start, Highlight contrast,
Roll-off start) built (study-hdr.md H39). Fog controls: the v2.4.2 queue, item 1. The H39 rows belonged to the hdr
branch's curve, not carried into plan-hdr-final; whether this still applies is not recorded.

## Evidence

- Work queue row (history): "HDR (and SDR): volumetric fog flattens contrast"; screenshots 13.18.33 (HDR) and 13.21.21
  (SDR), the fog shot 13.17.49.

## Timeline

- 2026-11-21: reported; curve rows built (H39), fix built.
- 2026-11-22: fog controls researched (study-fog.md), moved to the v2.4.2 queue; plan-hdr-final drops the hdr branch's
  SDR-look curve.
