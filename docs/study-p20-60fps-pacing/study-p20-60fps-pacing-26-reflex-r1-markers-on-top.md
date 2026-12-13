Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 26

## 26. Reflex R1 markers on top of LOW priority (M1, 2026-11-29): slightly worse, off again

Build `91c2fd3` (merge of `reflex-markers`), HDR10, 237 cap, same spot, `GOW3_QUEUE_PRIORITY=low` +
`GOW3_REFLEX_MARKERS=1` ("Vulkan: Reflex frame markers R1 ... on"). PresentMon `pm/p20-m1-markers-20261129-184155`
(with the frame trace) and `-185022` (without).

| HDR10 237, LOW | avg | 1% low | 0.1% low | sd | presents sd | in present call |
|---|---|---|---|---|---|---|
| Q1, no markers | 226.5 | 209.0 | 188.8 | 0.098 | 0.063 | 0.122 |
| M1 + frame trace | 223.9 | 202.0 | 172.9 | 0.118 | 0.095 | 0.153 |
| M1, no trace | 223.7 | 205.0 | 173.6 | 0.116 | 0.105 | 0.150 |

- The user saw small 0.1% spikes while panning, as with R1 modes 1 and 2 in November.
- The trace is not the cause (both M1 runs agree). The markers make our presents less even, and the present call
  is ~0.03 ms longer (more marker calls).
- M2 not run. `GOW3_REFLEX_MARKERS` stays off (default).

Left untried: **R2**, the simulation markers from the game thread's own frame (and possibly Reflex's sleep there).
- No hook for the game thread's frame exists yet.
- Candidate anchor: the game thread's once-per-frame guest wait. GOW3_WAIT_SITES (dev) lists waits by guest call
  site with calls/s; at a 119 cap a per-frame wait shows ~119/s. It does not record the thread yet.
