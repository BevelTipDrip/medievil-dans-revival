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


def spectral_offsets(X, win, min_order):
    """Each picture's place in the order recovered from image similarity (spectral seriation of overlapping
    windows: the Fiedler vector of a Gaussian affinity on the mean grey difference), minus its present
    position; the median over the windows that hold it away from their edges. None where no window had a
    clear order (a still view: no motion to order by). + = content from later than its place."""
    n = len(X)
    win = min(win, n)
    step = max(1, win // 3)
    starts = list(range(0, n - win + 1, step))
    if starts[-1] != n - win:
        starts.append(n - win)
    votes = [[] for _ in range(n)]
    edge = win // 6
    for s in starts:
        W_ = X[s:s + win]
        D = np.stack([np.mean(np.abs(W_ - W_[i]), axis=1) for i in range(win)])
        pos = D[D > 0]
        if pos.size == 0:
            continue
        sig = float(np.median(pos))
        A = np.exp(-(D / sig) ** 2)
        L = np.diag(A.sum(1)) - A
        _, vecs = np.linalg.eigh(L)
        f = vecs[:, 1]
        rank = np.argsort(np.argsort(f)).astype(float)
        idx = np.arange(win, dtype=float)
        r = np.corrcoef(rank, idx)[0, 1]
        if r < 0:
            rank = win - 1 - rank
            r = -r
        if r < min_order:
            continue
        for k in range(win):
            g = s + k
            if (k >= edge or s == 0) and (k < win - edge or s + win == n):
                votes[g].append(rank[k] - k)
    return [int(round(float(np.median(v)))) if v else None for v in votes]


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
    ap.add_argument('--simple', action='store_true',
                    help='the neighbour test only (default: order each window of pictures by similarity)')
    ap.add_argument('--window', type=int, default=36, help='pictures per ordering window')
    ap.add_argument('--offset', type=int, default=2,
                    help='flag pictures this many places or more from their place in the recovered order')
    ap.add_argument('--min-order', type=float, default=0.9,
                    help='skip windows whose recovered order agrees less than this with present order (no motion)')
    ap.add_argument('--keep-repeats', action='store_true',
                    help='test every present (default: fold runs of the same picture into one first)')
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
    folded = 0
    if not a.keep_repeats and n:
        # A run of presents showing the same picture counts once (its first present): repeats (a game at
        # half the present rate, a movie) otherwise hide the frame before / after.
        keep = [0]
        for k in range(1, n):
            if float(np.mean(np.abs(imgs[order[k]] - imgs[order[keep[-1]]]))) >= a.repeat:
                keep.append(k)
        folded = n - len(keep)
        order = [order[k] for k in keep]
        times = [times[k] for k in keep]
        n = len(order)
        print(f'{folded} repeated presents folded: {n} distinct pictures')
    if n < 3:
        return

    def d(i, j):
        return float(np.mean(np.abs(imgs[order[i]] - imgs[order[j]])))

    flags = []
    repeats = 0
    if a.simple:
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
    else:
        offs = spectral_offsets(np.stack([imgs[k].ravel() for k in order]), a.window, a.min_order)
        for i in range(n):
            if offs[i] is not None and abs(offs[i]) >= a.offset:
                flags.append((i, offs[i]))

    lag = {}
    for fa, s in stages.items():
        if 'lag_end' in s:
            lag[fa] = (s.get('rhi_frame'), s.get('lag_start'), s['lag_end'])
    print(f'repeats {repeats}; out of order {len(flags)} ({100 * len(flags) / max(1, n - 2):.1f} %)')
    # UE4's View frame (GOW3_STALE_DETECT, stage B): the copy the GPU read and guest memory at stage B, as an
    # offset from the run's usual View - RHI frame difference (0 = the frame's own camera data).
    base = Counter(s['view_bound'] - s['rhi_frame'] for s in stages.values() if 'view_bound' in s and 'rhi_frame' in s)
    base = base.most_common(1)[0][0] if base else None

    def view_text(s):
        if base is None or 'view_bound' not in s:
            return ''
        r = s['rhi_frame'] + base
        return (f"; View {s['view_bound'] - r:+d} (guest at B {s['view_guest'] - r:+d}, draws {s['view_min'] - r:+d}.."
                f"{s['view_max'] - r:+d}, {'ring' if s.get('view_ring') else 'off ring'})")

    for i, off in flags[:a.list]:
        fa = int(tags[order[i]])
        l = lag.get(fa)
        lt = f'rhi frame {l[0]}, lag {l[1]:+d} -> {l[2]:+d}' if l else 'no lag row'
        rf = stages.get(fa, {}).get('gpu_image_refresh')
        rt = f'; {rf} GPU-drawn images re-uploaded' if rf else ''
        print(f'  {times[i]:9.3f} s  flip {fa}: belongs {off:+d} presents away; {lt}{view_text(stages.get(fa, {}))}{rt}')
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
        rc = Counter()
        for i in range(n):
            fa = int(tags[order[i]])
            refreshed = stages.get(fa, {}).get('gpu_image_refresh', 0) > 0
            rc[('out' if fa in flagged else 'in', refreshed)] += 1
        print('GPU-drawn image re-uploaded from guest memory in the frame (gpu_image_refresh):')
        print(f'  in-order: {rc[("in", True)]} with, {rc[("in", False)]} without;'
              f' out-of-order: {rc[("out", True)]} with, {rc[("out", False)]} without')
        if base is not None:
            ahead = {int(tags[order[i]]) for i, off in flags if off > 0}
            vt = defaultdict(Counter)
            for i in range(n):
                fa = int(tags[order[i]])
                s = stages.get(fa, {})
                if 'view_bound' in s:
                    k = s['view_bound'] - s['rhi_frame'] - base
                    vt[k]['ahead' if fa in ahead else 'out' if fa in flagged else 'in'] += 1
            print(f'View frame read by the GPU, offset from its own (View - RHI frame usually {base:+d}):')
            print('offset  in-order  ahead  behind')
            for k in sorted(vt):
                print(f'{k:+6d} {vt[k]["in"]:9d} {vt[k]["ahead"]:6d} {vt[k]["out"]:7d}')


if __name__ == '__main__':
    main()
