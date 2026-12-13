Part of [fix-inventory](../fix-inventory.md) · section 10

## 9. Diagnostics worth taking

All off unless set; none changes behaviour. `GOW3_PERF_DIAG` (host-copy waits, render-pass ends and switches by
caller, barriers by site with stages / layouts / image size, write-fault downloads by guest instruction and by who
made the page GPU-written), `GOW3_SECTIONS` (above), `GOW3_SLOW_FRAMES=<x>` (what slow frames did against samples),
`GOW3_FLIP_TRACE=<csv>` (per-frame pipeline stages from submit to present, `gpu_ready`; tools `research/tools/flip_*.py`),
`GOW3_LONG_WAITS=1` (GPU waits >= 1 ms by site), `GOW3_GPU_PROFILE` (fixed: frames end at the display pass, timestamps
read without waiting, slow passes by growth), `GOW3_TEXCACHE_STATS`, `GOW3_HOST_MAP_STATS`, `GOW3_WAIT_SITES`, the
background log writer (`gpu/shim/gow3_async_log.h`: ~30 unbuffered printf a slow frame on the flip path were the
stutter in logged runs, N-8), Nsight support (`GOW3_SKIP_TOOL_INFO=1`: Nsight Systems' layer crashes on
`vkGetPhysicalDeviceToolProperties`; `GOW3_STDOUT_FILE`; `run-game.ps1 -Nsys` / `-Ngfx`), a minidump on any fatal fault
including faults inside winpthreads (`b01661e`, `5247265`, `513ca7f`; `GOW3_CRASH_DUMP=0` / `=full`).
