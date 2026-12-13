---
id: ue4-cvar-candidates
kind: issue
title: "UE4 cvar candidates from the framedsc list: one boot test each"
state: open
opened: 2026-11-21
updated: 2026-11-21
aliases:
  - N-9 streaming set
cards:
  - "[[ue4-cvars-tool]]"
  - "[[S1-streaming]]"
  - "[[engine-cap-cvars]]"
docs:
  - notes-ue4-cvars-framedsc.md
  - study-eop-wait-site.md
---
## Now (2026-11-21)

Ideas (2026-11-21), one boot test each: mip bias offset under DLSS / FSR, PS4 command buffer split size / continuous
submits, the fog grid (set by the PS4 device profile, so a live row, not the boot pak), emitter spawn rate on the
Deck, GT sync type / one-frame thread lag (now ue4-frame-sync-cvars), the never-run N-9 streaming set, TAA sharpness,
FX.AllowGPUSorting (only if a capture shows GPU sort passes). Also closes study-eop-wait-site's "ini overrides" check:
no game ini sets the PS4 submit cvars.

## Evidence

- Work queue row (history): "UE4 cvar candidates (framedsc list)"; the full list in
  C:\Users\Ty\MediEvil\reference-pages\framedsc-ue4-commands-findings.md (outside the repo).

## Timeline

- 2026-11-21: listed (notes-ue4-cvars-framedsc.md).
