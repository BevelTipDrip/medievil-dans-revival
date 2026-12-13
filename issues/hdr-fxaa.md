---
id: hdr-fxaa
kind: issue
title: "FXAA with HDR: the HDR target's 2-bit alpha makes FXAA's luma input useless"
state: open
opened: 2026-11-21
updated: 2026-11-22
aliases: []
cards:
  - "[[hdr-output]]"
docs:
  - study-hdr.md
  - plan-hdr-final.md
---
## Now (2026-11-22)

Found (2026-11-21, H38): the HDR target's alpha has 2 bits, so FXAA's luma input is useless; block or fix
`ue4_aa=fxaa` while HDR is on. plan-hdr-final step 6 lists "grain / FXAA luma" for later. Not fixed as far as the
queue records.

## Evidence

- Work queue row (history): "FXAA with HDR".

## Timeline

- 2026-11-21: found (H38).
- 2026-11-22: listed for later in plan-hdr-final.md step 6.
