Part of [plan-linux-deck](../plan-linux-deck.md) · section 18

## Native run 1 (2026-11-03, AppImage of `8072f54`, `GOW3_FRAME_STATS=1`; log `data/deck-native-1.log`, partial)

Same settings as Proton run 4 (720p borderless, VSync off, limit 0, precise tick off, stale readbacks). 56 windows:
mostly **60 FPS, worst 21-25 ms** in the graveyard (Proton: 48-54, worst 34-35 ms); a stretch at 93-99 FPS (so 60
is not a gamescope cap); heaviest windows 43-53 FPS with 0.6-1.1 s hitches (first visit: loads / shader builds).
Frame stats: stage B busy median 61%, **max 92%** (the PC's bottleneck, per-draw recording); GPU thread idle median
37%; draws median 1,192 / frame; **write faults 25-55k / s** (to compare with the PC); frame-time stddev median
2.2 ms, p99 median 21 ms. **Native is clearly ahead of Proton**; Wine overhead was a large part of the Proton drop.
Next: where 60 caps without a limit; stage B per-draw cost on Zen 2; write-fault cost; the Deck defaults.
