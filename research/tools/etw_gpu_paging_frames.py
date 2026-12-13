"""Per presented frame: the OS-scheduled GPU DMA packets (video-memory paging, and the contexts Windows still
schedules itself) and how long they ran, from the graphics kernel's packet events of a WPR JitterGpu capture.

    py -3.14 etw_gpu_paging_frames.py <export.csv> <trace.etl> <flip-trace.csv> <from_s> <to_s>
                                      [--slow MS] [--normal MS]

    export.csv      etw_export.py export of the capture (wpr-jitter.wprp!JitterGpu: capture-session.ps1 -Gpu or
                    wpr-session.ps1 -Gpu); only Microsoft-Windows-DxgKrnl rows are read
    trace.etl       the capture itself (its start time, through etw_common.etl_span / xperf)
    flip-trace.csv  the run's flip trace (needs the `wall` row, build d032cd4 or later); frames are cut at its
                    `presented` times mapped to ETW time (etw_common.flip_to_etw)
    from_s, to_s    the window in ETW seconds (from the ETL start), as for the other etw_* tools
    --slow MS       frames longer than this are slow (default 4.7: the 237 FPS cap is 4.22 ms)
    --normal MS     frames shorter than this are normal (default 4.4)

With hardware-accelerated GPU scheduling (HAGS) the game's own queues run without DmaPacket Start / Stop events
(etw_gpu_queue_frames.py replays those); what still has them is scheduled by Windows: the paging context
(System; its QueuePacket type is 8) and some contexts of the game and of other processes. A packet runs from its
DmaPacket/win:Start to the DmaPacket/win:Stop of the same context whose uliCompletionId is the Start's
uliSubmissionId. Its owner is the process of the context's QueuePacket/win:Start events.

Output:
  normal / slow lines: the frames' count (n), then per packet label the mean running time per frame (ms; only the
    part inside the frame) and the mean number of packets that overlap a frame (pk). A label is
    <owner, 18 characters>:<context handle's last 6 hex digits>:type<DmaPacket/Start PacketType> (in the
    2026-12-12 capture: the game's OS-scheduled context type 0, System's paging context type 1).
  The number of paired packets in the whole export, and how many of those starting in the window ran over 0.2 ms;
    the first 30 of them: start-end (ETW s), length (ms), label.
No paging and no other process in the slow frames means Windows' memory management did not hold the GPU there.
"""
import argparse
import collections
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import etw_common  # noqa: E402


def read_spans(path):
    """{context: owner process} and [(start, stop, context, DmaPacket/Start payload)] from the export."""
    owner = {}
    starts, spans = {}, []
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if not line.startswith('Microsoft-Windows-DxgKrnl/'):
                continue
            p = [x.strip() for x in line.split(',')]
            if not p[1].isdigit():
                continue  # a header line
            name = p[0][len('Microsoft-Windows-DxgKrnl/'):]
            t = int(p[1]) / 1e6
            pay = p[9:]
            if name == 'QueuePacket/win:Start' and len(pay) >= 10 and not pay[3].startswith('['):
                owner.setdefault(pay[0], p[2].split('(')[0].strip())
            elif name == 'DmaPacket/win:Start' and len(pay) >= 5:
                starts[(pay[0], pay[3])] = (t, pay)  # hContext, uliSubmissionId
            elif name == 'DmaPacket/win:Stop' and len(pay) >= 4:
                key = (pay[0], pay[2])  # hContext, uliCompletionId
                if key in starts:
                    s, spay = starts.pop(key)
                    spans.append((s, t, pay[0], spay))
    return owner, spans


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


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('export')
    ap.add_argument('etl')
    ap.add_argument('flip')
    ap.add_argument('from_s', type=float)
    ap.add_argument('to_s', type=float)
    ap.add_argument('--slow', type=float, default=4.7, help='slow frames: longer than this many ms (default 4.7)')
    ap.add_argument('--normal', type=float, default=4.4,
                    help='normal frames: shorter than this many ms (default 4.4)')
    args = ap.parse_args()
    t0, t1 = args.from_s, args.to_s

    owner, spans = read_spans(args.export)
    presented = presented_times(args.etl, args.flip, t0, t1)

    def label(ctx, spay):
        return f'{owner.get(ctx, "?")[:18]}:{ctx[-6:]}:type{spay[2]}'

    big = [(s, e, label(c, sp)) for s, e, c, sp in spans if e - s > 0.0002 and t0 <= s <= t1]
    frames = []
    for a, b in zip(presented, presented[1:]):
        if a < t0 or b > t1:
            continue
        per = collections.Counter()
        cnt = collections.Counter()
        for s, e, c, sp in spans:
            if e < a or s > b:
                continue
            per[label(c, sp)] += max(0.0, min(b, e) - max(a, s))
            cnt[label(c, sp)] += 1
        frames.append(((b - a) * 1e3, per, cnt))
    keys = sorted({k for _, per, _ in frames for k in per})
    for name, sel in ((f'normal <{args.normal:g}', [f for f in frames if f[0] < args.normal]),
                      (f'slow >{args.slow:g}', [f for f in frames if f[0] > args.slow])):
        if not sel:
            continue
        print(f'{name:12} n={len(sel):4}: ' + '; '.join(
            f'{k} {sum(f[1][k] for f in sel) / len(sel) * 1e3:.3f} ms ({sum(f[2][k] for f in sel) / len(sel):.2f} pk)'
            for k in keys))
    print(f'{len(spans)} OS-scheduled DMA packets in the export; over 0.2 ms in the window: {len(big)}')
    for s, e, k in big[:30]:
        print(f'  {s:.4f}-{e:.4f} {1e3 * (e - s):.2f} ms {k}')


if __name__ == '__main__':
    main()
