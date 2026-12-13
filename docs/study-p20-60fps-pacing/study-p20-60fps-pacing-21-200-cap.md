Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 21

## 21. 200 cap (new launcher / menu value, `437cbac`): the present layer runs alone again (2026-11-28 04:46)

Run: release build `437cbac`, 200 cap (Reflex interval 5000 us), overlays off, same spot.
- PresentMon `research-data/pm/p20-cap200-20261128-044641.csv` (F6, 60 s).
- WPR `research-data/wpr/p20-cap200-20261128-044706.etl` (saved before the hitch below, so the hitch is not in it).
- The global "Prefer native" from section 20 may still have been set; it has no effect either way (DXGI in every
  run).

| on screen | avg | 1% low | 0.1% low | sd | p99 | worst |
|---|---|---|---|---|---|---|
| 200 cap, without 49-54 s | 200.0 | **181.1** | 146.4 | **0.105 ms** | **5.22** | 7.90 |
| 237 cap (section 17) | 214.3 | 159.6 | 151.2 | 0.372 ms | 6.16 | 7.65 |

- The present's GPU work finishes 0.32 ms after the present call (p99 0.41) at 200, against 4.32 (p99 5.07) at 237.
  With ~0.33 ms of GPU idle per frame (4.67 ms of GPU work in 5.00 ms), NVIDIA's layer no longer shares the GPU
  with the next frame. **Confirmed: the 237 jitter is GPU saturation stretching the layer's work.**
- 49-54 s: a 23.4 ms present (and 28.8 ms on screen) with disturbed frames around it. That is a hitch in our
  presents, not the layer. It sets the whole run's 0.1% low (93.6). **Cause (the user, matched by time): WPR
  restarting its ring** after the F8 save. The save ran 04:47:06-04:47:31, the ETL was finished at 04:47:31, and the
  hitch is at 04:47:31.9. The 25 s of saving itself showed no stall. `capture-session.ps1` now restarts the ring only
  after a running PresentMon recording ends.

Practical rule (inferred): cap a little below what the GPU sustains in the heaviest views you care about. The cost
is the average (214 -> 200 here); the gain is steadier frames (on-screen 1% low +21 FPS, spread / 3.5).
