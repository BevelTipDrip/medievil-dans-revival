---
id: compiler-optimizations
kind: issue
title: "Compiler optimizations: a refined PGO later; Deck v3 retest, atrac9 ThinLTO, --gc-sections untested"
state: parked
opened: 2026-11-16
updated: 2026-11-16
aliases: []
cards:
  - "[[clang-pgo]]"
  - "[[cpu-level-windows]]"
  - "[[S1-v3-build]]"
  - "[[thinlto]]"
docs:
  - study-compiler-optimizations.md
---
## Now (2026-11-16)

(a) Clang PGO done and off (2026-11-16): average unchanged, gameplay spikes and lows worse (likely rare first-use
paths compiled as cold); `GOW3_PGO=use` opt-in; retry ideas on the card (gameplay-only training, rare code not cold),
parked. (b) x86-64-v3 / v4 run, not shipped: the baseline won. Open: re-test the Deck's v3 build (the user: it was
worse there, before the CPU-side fixes); atrac9 ThinLTO and `--gc-sections --icf=safe` untested. Each item proposed
before coding.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "Compiler optimizations" row.

## Timeline

- 2026-11-16: research done (study-compiler-optimizations.md): GOW3_PGO never worked with clang; OpenTuner rejected.
- 2026-11-16: (a) PGO run, off (card clang-pgo); (b) v3 / v4 run, not shipped (card cpu-level-windows); refined PGO
  later.
