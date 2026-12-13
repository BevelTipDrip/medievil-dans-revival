"""Per presented frame: what one GPU hardware queue did - executing, idle with no work queued, or blocked on a
semaphore wait - replayed from the graphics kernel's packet events of a WPR JitterGpu capture.

    py -3.14 etw_gpu_queue_frames.py <export.csv> <trace.etl> <flip-trace.csv> <queue> <from_s> <to_s>
                                     [--slow MS] [--normal MS]

    export.csv      etw_export.py export of the capture (wpr-jitter.wprp!JitterGpu: capture-session.ps1 -Gpu or
                    wpr-session.ps1 -Gpu); only Microsoft-Windows-DxgKrnl rows are read
    trace.etl       the capture itself (its start time, through etw_common.etl_span / xperf)
    flip-trace.csv  the run's flip trace (needs the `wall` row, build d032cd4 or later); frames are cut at its
                    `presented` times mapped to ETW time (etw_common.flip_to_etw)
    queue           the hardware queue's handle (hContext of its QueuePacket events): the game's busiest queue is
                    the top entry of etw_gpu_packets.py's "hardware queues" line over the same window
    from_s, to_s    the window in ETW seconds (from the ETL start), as for the other etw_* tools
    --slow MS       frames longer than this are slow (default 4.7: the 237 FPS cap is 4.22 ms)
    --normal MS     frames shorter than this are normal (default 4.4)

Needs hardware-accelerated GPU scheduling (HAGS): a command packet's completion is the DmaPacket/Info progress
event that reports its fence value. The queue's packets are replayed in submission order (SubmitSequence):
  command packet  QueuePacket/Start, packet type 0, last field = its progress fence value: queued at its Start,
                  finished when a 2-field DmaPacket/Info (hHwQueue, ProgressFenceValue, from the interrupt) reports
                  that fence value; a packet whose completion is not in the export is skipped
  wait packet     QueuePacket/Start whose 4th payload field is one sync object handle: blocks the queue from its
                  Start to its QueuePacket/Stop
  other packets   (signals with an object array, ...) take no queue time
A cursor walks through them: time before the next command packet's Start is idle with no work queued, time until a
wait packet's Stop is a semaphore wait, the rest up to the fence's completion is executing. Completions arrive in
interrupt batches, so the split between neighbouring packets is coarse; sums per frame are fine.

Output:
  queue <handle>: command packets, completions and wait packets of the queue in the whole export.
  One row per frame (two consecutive `presented` times inside the window):
    ETW t           the frame's end (the later `presented`), ETW seconds
    frame           present-to-present interval, ms
    exec            ms the queue was executing work
    idle_noqueue    ms the queue had nothing queued (the GPU waited for a submission)
    idle_wait:<id>  ms the queue was blocked on a wait packet for sync object <id> (its handle's last 6 hex
                    digits); one column per object seen
    <== SLOW        the frame is over --slow
  Summary: the normal and slow frames' count, mean frame ms and mean ms of each column.
The columns of a frame add up to about its length when the queue's packets cover it.

First use: the knowledge base's issues/graveyard-static-jitter.md (Evidence: the 2026-12-12 07:53 capture).
"""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import etw_common  # noqa: E402


def read_packets(path, ctx):
    """{SubmitSequence: packet} of the queue and {fence value: completion time} from the export."""
    packets = {}
    done = {}
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if not line.startswith('Microsoft-Windows-DxgKrnl/') or ctx not in line:
                continue
            p = [x.strip() for x in line.split(',')]
            name = p[0][len('Microsoft-Windows-DxgKrnl/'):]
            if not p[1].isdigit():
                continue  # a header line
            t = int(p[1]) / 1e6
            pay = p[9:]
            if pay[0] != ctx:
                continue
            if name == 'QueuePacket/win:Start':
                if pay[1] == '0' and len(pay) >= 10 and pay[-1].isdigit():  # command packet
                    packets[int(pay[2])] = {'kind': 'cmd', 'submit': t, 'fence': int(pay[-1]), 'tid': p[3]}
                elif len(pay) >= 5 and pay[3].startswith('0x') and not pay[3].startswith('['):  # wait packet
                    packets[int(pay[1])] = {'kind': 'wait', 'start': t, 'obj': pay[3], 'value': pay[4],
                                            'tid': p[3]}
                else:  # signal packets and others: instant for the queue
                    try:
                        packets[int(pay[1])] = {'kind': 'other', 'start': t, 'tid': p[3]}
                    except ValueError:
                        pass
            elif name == 'QueuePacket/win:Stop':
                seq = int(pay[2])
                if seq in packets:
                    packets[seq]['stop'] = t
            elif name == 'DmaPacket/win:Info' and len(pay) == 2:
                done[int(pay[1])] = t
    return packets, done


def presented_times(etl, flip, t0, t1):
    """The flip trace's `presented` times in ETW seconds, around [t0, t1]."""
    start_local, _ = etw_common.etl_span(etl)
    to_etw = etw_common.flip_to_etw(flip, start_local)
    presented = []
    with open(flip, newline='') as f:
        for r in csv.DictReader(f):
            if r['stage'] == 'presented':
                s = to_etw(int(r['ns'])) / 1e6
                if t0 - 0.05 <= s <= t1 + 0.05:
                    presented.append(s)
    presented.sort()
    return presented


def replay(packets, done):
    """[(begin, end, kind)]: the queue's time as executing / idle with nothing queued / waiting on an object."""
    segments = []
    cursor = None
    for seq in sorted(packets):
        pk = packets[seq]
        if pk['kind'] == 'cmd':
            end = done.get(pk['fence'])
            if end is None:
                continue
            if cursor is None:
                cursor = pk['submit']
            if pk['submit'] > cursor:
                segments.append((cursor, pk['submit'], 'idle_noqueue'))
                cursor = pk['submit']
            if end > cursor:
                segments.append((cursor, end, 'exec'))
                cursor = end
        elif pk['kind'] == 'wait' and 'stop' in pk and cursor is not None:
            if pk['start'] > cursor:
                segments.append((cursor, pk['start'], 'idle_noqueue'))
                cursor = pk['start']
            if pk['stop'] > cursor:
                segments.append((cursor, pk['stop'], 'idle_wait:' + pk['obj'][-6:]))
                cursor = pk['stop']
    return segments


def overlap(a0, a1, b0, b1):
    return max(0.0, min(a1, b1) - max(a0, b0))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('export')
    ap.add_argument('etl')
    ap.add_argument('flip')
    ap.add_argument('queue')
    ap.add_argument('from_s', type=float)
    ap.add_argument('to_s', type=float)
    ap.add_argument('--slow', type=float, default=4.7, help='slow frames: longer than this many ms (default 4.7)')
    ap.add_argument('--normal', type=float, default=4.4,
                    help='normal frames: shorter than this many ms (default 4.4)')
    args = ap.parse_args()
    ctx, t0, t1 = args.queue, args.from_s, args.to_s

    packets, done = read_packets(args.export, ctx)
    presented = presented_times(args.etl, args.flip, t0, t1)
    segments = replay(packets, done)

    print(f'queue {ctx}: {sum(1 for p in packets.values() if p["kind"] == "cmd")} command packets, '
          f'{len(done)} completions, {sum(1 for p in packets.values() if p["kind"] == "wait")} waits')
    kinds = sorted({k for _, _, k in segments})
    print(f'{"ETW t":>10} {"frame":>6} | ' + ' '.join(f'{k:>14}' for k in kinds))
    rows = []
    for a, b in zip(presented, presented[1:]):
        if a < t0 or b > t1:
            continue
        per = {k: 0.0 for k in kinds}
        for s0, s1, k in segments:
            if s1 < a or s0 > b:
                continue
            per[k] += overlap(a, b, s0, s1)
        rows.append((a, (b - a) * 1e3, per))
        flag = ' <== SLOW' if (b - a) * 1e3 > args.slow else ''
        print(f'{b:10.4f} {(b - a) * 1e3:6.2f} | ' + ' '.join(f'{per[k] * 1e3:14.2f}' for k in kinds) + flag)

    slow = [r for r in rows if r[1] > args.slow]
    norm = [r for r in rows if r[1] < args.normal]
    for label, group in ((f'normal (<{args.normal:g} ms)', norm), (f'slow (>{args.slow:g} ms)', slow)):
        if group:
            print(f'{label:18} n={len(group):4}  frame {sum(r[1] for r in group) / len(group):5.2f} ms  ' +
                  '  '.join(f'{k} {sum(r[2][k] for r in group) / len(group) * 1e3:5.2f}' for k in kinds))


if __name__ == '__main__':
    main()
