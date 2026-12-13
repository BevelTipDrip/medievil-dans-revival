Part of [study-p20-60fps-pacing](../study-p20-60fps-pacing.md) · section 29

## 29. R2b (the Reflex sleep on the game thread, `849a292`): unusable; Reflex markers retired (2026-11-29)

Run 20:20, `GOW3_REFLEX_MARKERS=4`, LOW priority, HDR10, 237 cap; no PresentMon capture.
- The user: **the cap was no longer enforced**. The frame rate bounced off the VSync limit, and even in a heavier
  view below the cap there was a lot of jitter and visible judder.
- Log: no fault, normal exit. Pairing broke down: "of 5000 frames at stage A, 2329 had the game thread's start,
  2671 not" (R2a: 4927).
- Inference: with the sleep on the game thread, the first-wake-after-a-flip-submit gate misses about half the frames.
  Reflex's sleep / simulation / present model no longer lines up, and its minimum interval is not applied to the
  presents (which no longer wait).

**Verdict: every Reflex marker variant (R1 modes 1 / 2, M1, R2a, R2b) is worse than plain Reflex here.**
- `GOW3_REFLEX_MARKERS` stays off. The code stays behind the switch (card present/reflex-markers-r1).
- Best configuration measured: plain Reflex (sleep before the present) + the graphics queue at LOW global priority.
  At HDR10 237 while panning: 227.1 average, 1% low 210.1, 0.1% low 202.6, sd 0.110 ms (section 28).

Next: LOW priority as a real setting (section 25 open items).
