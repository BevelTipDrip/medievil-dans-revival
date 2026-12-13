---
id: frame-generation
kind: issue
title: DLSS / FSR frame generation
state: open
opened: 2026-11-03
updated: 2026-11-03
aliases:
  - QoL 2
  - order 2026-10-30 item 5
cards:
  - "[[ue4-dlaa]]"
  - "[[ue4-fsr]]"
  - "[[ue4-motion-vectors]]"
docs:
  - plan-fsr-frame-generation.md
  - plan-dlss.md
  - plan-ue4-motion-vectors.md
---
## Now (2026-11-03)

Open since 2026-11-03: after item 1's inputs (the UE4 frame map and motion vectors). The FSR FG API is linked with no
caller; DLSS FG through NGX Vulkan. The user's decisions (2026-11-03): SR before FG; DLSS-G paces itself after our
hand-off. The row was not updated since; SR has shipped meanwhile (cards ue4-dlaa, from 2.3.0, and ue4-fsr), so the
precondition may be met: the user to confirm the next step.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's quality-of-life list" item 2 and "The user's order
  (2026-10-30)" item 5.

## Timeline

- 2026-10-30: the user's order item 5: DLSS / FSR for slower GPUs and CPUs.
- 2026-11-03: QoL item 2; decisions: SR before FG, DLSS-G paces itself after our hand-off
  (study-mgs2-temporal-for-ue4.md).
