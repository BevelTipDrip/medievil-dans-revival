Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 16

## 14. T10e and defaults (2026-11-27)

T10e (fix (b) `=1` + fix D, trace, 237 FPS, the drain-pipe / farmhouse corner, jumps and wall swings): the user,
"over numerous attempts, Dan never got stuck; he might hang in the air for a moment, then drops to the ground"; 28 fix
D unsticks, all "moved to" a verified free spot, no "no free spot". Both are launcher Performance patches, on by
default: "Unstick Dan from geometry" (`perf_dan_unstick`) and "Movement steps like 30 FPS" (`perf_dan_min_step`).
Fix B (`GOW3_DEPEN_MIN_MOVE`) stays off: no run ever reached fallback (iv).
