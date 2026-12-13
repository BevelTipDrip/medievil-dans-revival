Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 28

## 28. R2a (game-thread simulation start, `eb6c1fb`) against a like-for-like baseline: worse (2026-11-29)

Both runs: build `eb6c1fb`, HDR10, 237 cap, LOW priority, same spot; the first ~18 s still, then panning.
- M3: `GOW3_REFLEX_MARKERS=3`, `pm/p20-m3-r2a-20261129-192923`; log "4927 of 5000 frames had the game thread's
  start, 73 not, 0 dropped".
- Q1-pan: markers off, `pm/p20-q1-pan-20261129-195733`.

| on screen | avg | 1% low | 0.1% low | sd | present call |
|---|---|---|---|---|---|
| Q1-pan, still (0-18 s) | 227.3 | 205.6 | 172.4 | 0.110 | 0.139 |
| M3 R2a, still | 220.3 | 199.5 | 160.8 | 0.126 | 0.150 |
| Q1-pan, panning (20-60 s) | **227.1** | **210.1** | **202.6** | **0.110** | 0.143 |
| M3 R2a, panning | 223.2 | 203.0 | 179.9 | 0.153 | 0.152 |

**Confirmed: every marker mode tried makes pacing worse than plain Reflex** (R1 modes 1 and 2 in November; M1
section 26; R2a here). R2a: -4 FPS average, -7 on the 1% low and -23 on the 0.1% low while panning, sd +40%.
- R2a's pairing works (98.5%), so this is not wrong IDs. The likely reason [inference]: with markers, Reflex's
  low-latency mode actively shortens the CPU-to-GPU queue (sleeps longer and more variably), costing throughput
  and evenness on this GPU-bound, deeply pipelined path. Plain Reflex, which sees ~0 CPU time per frame, sleeps
  only to the cap.
- R2b (the sleep at the game thread's frame start) remains possible with the same hook, but on this evidence
  markers work against us. `GOW3_REFLEX_MARKERS` stays off.
