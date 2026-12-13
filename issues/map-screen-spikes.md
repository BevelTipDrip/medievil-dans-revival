---
id: map-screen-spikes
kind: issue
title: Small frame-time spikes on the map screen at 237 FPS (4.22 ms average, steady spikes to 4.7-5.2 ms)
state: open
opened: 2026-11-12
updated: 2026-11-12
aliases:
  - QoL 14
cards: []
---
## Now (2026-11-12)

On the map screen at 237 FPS frames average 4.22 ms with steady small spikes to about 4.7-5.2 ms, with the game's own
TAA too (T-F3 / T-F4: the upscaler hook's cost removed, these remain). To chase with traces (frame trace, sampling
profiler, GPU timestamps), not toggles. No later entry.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "The user's quality-of-life list" item 14.

## Timeline

- 2026-11-12: reported (the user); T-F3 / T-F4 removed the upscaler hook's cost.
