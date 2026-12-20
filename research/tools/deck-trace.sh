#!/bin/bash
# Steam Deck system trace for a few seconds (run ON the Deck, with sudo): every scheduler switch and wake-up on
# every core, CPU clock changes, and the graphics driver's job events (handed to the hardware, finished) for the
# game and for gamescope. The Deck's counterpart of the PC's WPR / Nsight captures (issue deck-frame-pacing).
#
#   sudo ~/MediEvil/deck-trace.sh NAME [SECONDS]      default 20 s
#
# From the PC, while the game runs on the Deck:   ssh -t deck sudo /home/deck/MediEvil/deck-trace.sh NAME 20
# Writes ~/medievil-trace/NAME.txt.zst (trace-cmd's text report, zstd), NAME.threads.txt (the game's thread ids and
# names), NAME.record.log. Timestamps are CLOCK_MONOTONIC (-C mono), the clock the game's frame timing trace and
# frame tables use (std::chrono::steady_clock), so the two line up without marks.
# Nothing is installed or changed: trace-cmd ships with SteamOS; the trace buffers are freed when it ends.
set -eu
name=${1:?NAME}; secs=${2:-20}
[ "$(id -u)" = 0 ] || { echo 'Run with sudo.' >&2; exit 1; }
out=/home/deck/medievil-trace
mkdir -p "$out"
dat=$out/$name.dat
game=$(pgrep -x medievil-runtim | head -1 || true)
[ -n "$game" ] || echo 'Note: the game is not running; tracing the system as it is.' >&2
# The GPU / CPU clocks, GPU busy % and power beside the trace (apu_trace.py, the same clock), when the game runs.
apu=/home/deck/MediEvil/apu_trace.py
if [ -f "$apu" ] && pgrep -x medievil-runtim > /dev/null; then
    python3 "$apu" --seconds "$secs" --interval 8 --out "$out/$name.apu.csv" > "$out/$name.apu.log" 2>&1 &
fi
echo "Tracing for $secs s ..."
trace-cmd record -C mono -b 20000 -o "$dat" \
    -e sched:sched_switch -e sched:sched_wakeup -e sched:sched_wakeup_new -e sched:sched_migrate_task \
    -e power:cpu_frequency \
    -e amdgpu:amdgpu_cs_ioctl -e amdgpu:amdgpu_sched_run_job \
    -e gpu_scheduler:drm_sched_job_queue -e gpu_scheduler:drm_sched_job_run -e gpu_scheduler:drm_sched_job_done \
    -e dma_fence:dma_fence_signaled -e drm:drm_vblank_event \
    sleep "$secs" > "$out/$name.record.log" 2>&1
# The game's threads (tid, name) and the clocks at the end, for the analysis.
: > "$out/$name.threads.txt"
if [ -n "$game" ] && [ -d "/proc/$game" ]; then
    for t in /proc/"$game"/task/*; do echo "${t##*/} $(cat "$t/comm" 2>/dev/null)"; done > "$out/$name.threads.txt"
fi
echo "Converting ..."
trace-cmd report -t -i "$dat" 2> "$out/$name.report.err" | zstd -q -T0 -3 -f -o "$out/$name.txt.zst"
rm -f "$dat"
chown -R deck:deck "$out"
ls -la "$out" | grep -F "$name" || true
echo "Done: $out/$name.txt.zst"
