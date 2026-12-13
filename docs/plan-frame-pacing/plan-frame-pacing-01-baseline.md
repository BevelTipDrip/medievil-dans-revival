Part of [plan-frame-pacing](../plan-frame-pacing.md) · section 01

## Baseline (build `bc0e1d6`, race fix L5)

- Stats: T-L5 session 1, Graveyard idle, 4K boot, console, pipeline on
  ([data/t-l5-pipe-on-2026-10-18.log](../data/t-l5-pipe-on-2026-10-18.log)): FPS per 5 s min 34.8 / p10 91.4 /
  median 102.3 / p90 133.4; frame-time stddev median 1.95 ms; p99 median 13.53 ms, max 39.68 ms.
- Profile (mixed session, build `684cd8f`, `research-data\samples\i2-profile-4k-2`): stage B 15.3% in
  `RunEventWriteEop` → `ProcessDownloadImages` yielding (6.7% in `WaitHostCopies`' loop, the rest likely
  `Gow3Copy::WaitAsync`); ~12% image churn `ResolveOverlap` → `FreeImage` → `VirtualProtect`; 5% flip GPU wait.
