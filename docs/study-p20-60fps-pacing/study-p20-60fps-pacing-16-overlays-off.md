Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 16

## 16. Overlays off (2026-11-28 02:51, stock build `ed284fb` settings, F1 off): H6 confirmed

Setup: NVIDIA Overlay and RTSS not running (Discord and NVIDIA's FvContainer still running in the background), 60
cap, Reflex, same spot. PresentMon `research-data/pm-p20-nooverlay.csv` (7,199 presents). Chart:
`research-data/p20/p20-overlay-ab.png` (`scratchpad/p20/pm_plot.py`).

| On screen (msBetweenDisplayChange) | sd | worst | 1% low | 0.1% low |
|---|---|---|---|---|
| A1, NVIDIA overlay on | 0.366 ms | 19.8 ms | 53.3 | 51.1 |
| overlays off, whole run | 0.166 ms | 24.2 ms | 58.2 | 51.4 |
| overlays off, after t = 20 s (the two spikes at 2 and 6 s follow clicking back into the game) | **0.038 ms** | **17.0 ms** | **59.5** | **59.0** |

Other numbers with the overlays off:
- msUntilDisplayed after 20 s: p99 0.43, max 0.72 ms (A1: p99 1.94, max 3.87).
- msInPresentAPI halved: mean 0.128 vs 0.283 ms (an overlay's hook in the present).
- Our presents are the same in both runs (sd 0.015 / 0.019 ms).

**Confirmed: the uneven on-screen pacing at a 60 cap came from the overlays, not from the port.** The bursts of late
flips with a 50 ms period (section 15) were overlay / composition work delaying the flip. The port's present path
(Reflex, presenting on the vblank thread) is flat to 0.02 ms. F1 (section 14) was aimed at a race that does not
explain it.

Open:
- Which overlay: the NVIDIA overlay (performance panel / FrameView), RTSS's OSD, or both. One at a time, PresentMon
  as the meter.
- Whether the 237-cap 1% lows (~180) and the panning judder there have the same source.
- Pick a measuring method that does not disturb the measurement: PresentMon, or the overlay with the fewest flip
  delays.
