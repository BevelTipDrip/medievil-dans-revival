"""Frames shown out of order (issue #5), from GOW3_STALE_DETECT's thumbnails and the flip trace.

    py -3.14 research/tools/flip_order.py <flip-trace-....csv> [--thumbs <file>] [--from S] [--to S] [--list N]

Thumbnails: <trace>-thumbs.bin (header "GOW3THUMB1", u32 w, u32 h; per frame i64 flip_arg, i64 ns, w*h grey bytes).
Each presented frame is compared with its neighbours in present order (mean absolute grey difference):
- repeat: the same picture as the frame before (d < --repeat);
- out of order: the frames before and after it are closer to each other than either is to it, i.e. it does not
  belong between them. Its place: the nearest other frame within +-8 (offset in presents: + = from later).
Joined with the detector's lag rows (rhi_frame, lag_start, lag_end) by flip_arg: a table of out-of-order frames
by lag_end, the test of the hypothesis (design-stale-read-detector.md: out of order <=> lag_end >= 3..4).
Without a flip trace (a .bin only), frames are taken in file order.
"""
import argparse
import csv
import os
import sys
from collections import Counter, defaultdict

import numpy as np


def read_thumbs(path):
    with open(path, 'rb') as f:
        if f.read(10) != b'GOW3THUMB1':
            sys.exit(f'{path}: not a thumbnail file')
        w, h = np.frombuffer(f.read(8), np.uint32)
        data = f.read()
    rec = 16 + int(w) * int(h)
    n = len(data) // rec
    arr = np.frombuffer(data[:n * rec], np.uint8).reshape(n, rec)
    tags = arr[:, :8].copy().view(np.int64).ravel()
    ns = arr[:, 8:16].copy().view(np.int64).ravel()
    imgs = arr[:, 16:].reshape(n, int(h), int(w)).astype(np.float32)
    return tags, ns, imgs


def read_trace(path):
    stages = defaultdict(dict)
    with open(path, newline='') as f:
        for row in csv.reader(f):
            if len(row) < 3 or row[0] in ('stage', 'start', 'wall'):
                continue
            stages[int(row[1])].setdefault(row[0], int(row[2]))
    return stages


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('trace', help='flip-trace CSV (or a -thumbs.bin alone)')
    ap.add_argument('--thumbs')
    ap.add_argument('--from', dest='t0', type=float, default=0.0, help='seconds since the trace start')
    ap.add_argument('--to', dest='t1', type=float, default=1e9)
    ap.add_argument('--repeat', type=float, default=0.6, help='grey difference below which two frames are equal')
    ap.add_argument('--ratio', type=float, default=0.6,
                    help='out of order when d(before, after) < ratio * min(d(before, it), d(it, after))')
    ap.add_argument('--list', type=int, default=40, help='list the first N out-of-order frames')
    a = ap.parse_args()

    if a.trace.endswith('.bin'):
        thumbs_path, stages = a.trace, {}
    else:
        thumbs_path = a.thumbs or os.path.splitext(a.trace)[0] + '-thumbs.bin'
        stages = read_trace(a.trace)
    tags, ns, imgs = read_thumbs(thumbs_path)
    index = {int(t): i for i, t in enumerate(tags)}
    if stages:
        shown = sorted((s['presented'], fa) for fa, s in stages.items() if 'presented' in s and fa in index)
        order = [index[fa] for _, fa in shown]
        times = [t / 1e9 for t, _ in shown]
    else:
        order = list(range(len(tags)))
        times = [t / 1e9 for t in ns]
    sel = [k for k, t in enumerate(times) if a.t0 <= t <= a.t1]
    order = [order[k] for k in sel]
    times = [times[k] for k in sel]
    n = len(order)
    print(f'{len(tags)} thumbnails, {n} presented frames in the window')
    if n < 3:
        return

    def d(i, j):
        return float(np.mean(np.abs(imgs[order[i]] - imgs[order[j]])))

    flags = []
    repeats = 0
    for i in range(1, n - 1):
        a_, b_ = d(i - 1, i), d(i, i + 1)
        if a_ < a.repeat:
            repeats += 1
            continue
        if b_ < a.repeat:
            continue
        if d(i - 1, i + 1) < a.ratio * min(a_, b_):
            near = min((j for j in range(max(0, i - 8), min(n, i + 9)) if j != i and abs(j - i) > 1),
                       key=lambda j: d(i, j), default=None)
            flags.append((i, near - i if near is not None else 0))

    lag = {}
    for fa, s in stages.items():
        if 'lag_end' in s:
            lag[fa] = (s.get('rhi_frame'), s.get('lag_start'), s['lag_end'])
    print(f'repeats {repeats}; out of order {len(flags)} ({100 * len(flags) / max(1, n - 2):.1f} %)')
    for i, off in flags[:a.list]:
        fa = int(tags[order[i]])
        l = lag.get(fa)
        lt = f'rhi frame {l[0]}, lag {l[1]:+d} -> {l[2]:+d}' if l else 'no lag row'
        print(f'  {times[i]:9.3f} s  flip {fa}: belongs {off:+d} presents away; {lt}')
    if lag:
        flagged = {int(tags[order[i]]) for i, _ in flags}
        tab = defaultdict(Counter)
        for i in range(1, n - 1):
            fa = int(tags[order[i]])
            if fa in lag:
                tab[min(lag[fa][2], 8)]['out' if fa in flagged else 'in'] += 1
        print('lag_end  in-order  out-of-order')
        for k in sorted(tab):
            print(f'{k:+7d} {tab[k]["in"]:9d} {tab[k]["out"]:13d}')


if __name__ == '__main__':
    main()
