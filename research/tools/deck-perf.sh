#!/bin/bash
# CPU samples of the running game on the Steam Deck, by thread, with the code addresses (perf, part of SteamOS).
#   sudo /home/deck/MediEvil/deck-perf.sh NAME [SECONDS] [THREAD-NAME-PATTERN]
# Default pattern: the game's task graph threads and its main thread. Writes ~/medievil-trace/NAME.perf.txt.zst
# (perf script: thread, time on CLOCK_MONOTONIC, address, call chain by frame pointers when the code keeps them),
# NAME.maps.txt (the process's memory map, to turn addresses into guest offsets) and NAME.threads.txt.
# Installs nothing; nothing stays running.
set -u
name=${1:?NAME}; secs=${2:-15}; pattern=${3:-TaskGraphThread|medievil-runtim}
[ "$(id -u)" = 0 ] || { echo "run with sudo"; exit 1; }
game=$(pgrep -x medievil-runtim | head -1); [ -n "$game" ] || { echo "the game is not running"; exit 1; }
out=/home/deck/medievil-trace; mkdir -p "$out"
for t in /proc/"$game"/task/*; do echo "${t##*/} $(cat "$t/comm" 2>/dev/null)"; done > "$out/$name.threads.txt"
tids=$(grep -E " ($pattern)" "$out/$name.threads.txt" | cut -d' ' -f1 | paste -sd,)
[ -n "$tids" ] || { echo "no thread matches $pattern"; exit 1; }
cat /proc/"$game"/maps > "$out/$name.maps.txt"
echo "Sampling $(echo "$tids" | tr ',' '\n' | wc -l) threads for $secs s ..."
# Besides the CPU samples: every wake-up these threads issue, with the call chain of the waker (who starts a task).
perf record -e cpu-clock -F 4000 -e sched:sched_wakeup -k CLOCK_MONOTONIC --call-graph fp -t "$tids" \
    -o "$out/$name.perf.data" -- sleep "$secs" > "$out/$name.perf.log" 2>&1
[ -s "$out/$name.perf.data" ] || { echo "perf recorded nothing:"; cat "$out/$name.perf.log"; exit 1; }
echo "Converting ..."
perf script -i "$out/$name.perf.data" -F tid,time,event,ip,sym,dso 2>> "$out/$name.perf.log" | zstd -q -T0 -3 -f -o "$out/$name.perf.txt.zst"
rm -f "$out/$name.perf.data"
chown -R deck:deck "$out"
ls -la "$out" | grep -F "$name" || true
echo "Done: $out/$name.perf.txt.zst"
