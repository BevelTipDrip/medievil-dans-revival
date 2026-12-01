"""UE4's camera per recorded frame, from GOW3_STALE_DETECT's View buffers (issue #5).

    py -3.14 research/tools/view_track.py <flip-trace-....csv> [--from S] [--to S] [--list N] [--offset BYTES]

Reads <trace>-views.bin (header "GOW3VIEW1", u32 size; per frame i64 flip_arg, i64 rhi frame, u32 ring, u32 0,
size bytes the GPU read, size bytes guest memory at stage B) and the flip trace (present order and times).

The camera's world position comes from a world-to-clip matrix in the View buffer (UE 4.21 FViewUniformShaderParameters:
WorldToClip is expected at byte 64; --offset picks another, --scan tries every 64-byte slot): the point whose clip
x, y and w are 0, for UE's row vectors (clip = [p 1] * M), solved as a 3x3 system. The first run picks the slot and
orientation whose path is smoothest. Then, in present order:
- the step from the previous frame and its component along the local path direction (the camera's course);
- "back": a step against the course (the camera returned to an earlier point of its path);
- the GPU's copy against guest memory at stage B (same camera or not).
"""
import argparse
import csv
import os
import sys
from collections import defaultdict

import numpy as np


def read_views(path):
    with open(path, 'rb') as f:
        if f.read(9) != b'GOW3VIEW1':
            sys.exit(f'{path}: not a View file')
        size = int(np.frombuffer(f.read(4), np.uint32)[0])
        data = f.read()
    rec = 24 + 2 * size
    n = len(data) // rec
    arr = np.frombuffer(data[:n * rec], np.uint8).reshape(n, rec)
    flip = arr[:, :8].copy().view(np.int64).ravel()
    frame = arr[:, 8:16].copy().view(np.int64).ravel()
    ring = arr[:, 16:20].copy().view(np.uint32).ravel()
    bound = arr[:, 24:24 + size]
    guest = arr[:, 24 + size:]
    return flip, frame, ring, bound, guest


def read_presents(path):
    pres = {}
    with open(path, newline='') as f:
        for row in csv.reader(f):
            if len(row) >= 3 and row[0] == 'presented':
                pres.setdefault(int(row[1]), int(row[2]))
    return pres


def camera(buf, offset, transpose):
    m = np.frombuffer(bytes(buf[offset:offset + 64]), np.float32).reshape(4, 4).astype(np.float64)
    if transpose:
        m = m.T
    cols = [0, 1, 3]
    A = m[:3, cols].T            # rows: clip component c, columns: p_i
    rhs = -m[3, cols]
    try:
        return np.linalg.solve(A, rhs)
    except np.linalg.LinAlgError:
        return np.full(3, np.nan)


def roughness(path):
    p = np.array(path)
    if len(p) < 5 or not np.all(np.isfinite(p)):
        return np.inf
    d2 = np.linalg.norm(p[2:] - 2 * p[1:-1] + p[:-2], axis=1)
    d1 = np.linalg.norm(p[1:] - p[:-1], axis=1)
    if np.median(d1) <= 1e-6:
        return np.inf
    return float(np.median(d2) / np.median(d1))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('trace')
    ap.add_argument('--from', dest='t0', type=float, default=0.0)
    ap.add_argument('--to', dest='t1', type=float, default=1e9)
    ap.add_argument('--offset', type=int, default=None, help='byte offset of the world-to-clip matrix')
    ap.add_argument('--scan', action='store_true', help='rank every 64-byte slot by path smoothness')
    ap.add_argument('--list', type=int, default=40)
    a = ap.parse_args()

    flip, frame, ring, bound, guest = read_views(os.path.splitext(a.trace)[0] + '-views.bin')
    pres = read_presents(a.trace)
    order = sorted((pres[int(f)], k) for k, f in enumerate(flip) if int(f) in pres)
    order = [(t / 1e9, k) for t, k in order if a.t0 <= t / 1e9 <= a.t1]
    print(f'{len(flip)} View buffers, {len(order)} presented in the window, {int(ring.sum())} from the ring')
    if len(order) < 5:
        return
    sample = [k for _, k in order[: min(len(order), 600)]]

    candidates = []
    offsets = range(0, bound.shape[1] - 63, 64) if a.scan or a.offset is None else [a.offset]
    for off in offsets:
        for tr in (False, True):
            r = roughness([camera(bound[k], off, tr) for k in sample])
            candidates.append((r, off, tr))
    candidates.sort()
    if a.scan:
        for r, off, tr in candidates[:8]:
            print(f'  slot {off:5d}{" T" if tr else "  "}: roughness {r:.3f}')
    r, off, tr = candidates[0]
    print(f'camera from the matrix at byte {off}{" (transposed)" if tr else ""}, roughness {r:.3f}')

    cam_b = {k: camera(bound[k], off, tr) for _, k in order}
    cam_g = {k: camera(guest[k], off, tr) for _, k in order}
    ks = [k for _, k in order]
    times = [t for t, _ in order]
    pos = np.array([cam_b[k] for k in ks])
    backs = []
    differs = 0
    lines = []
    for i in range(1, len(ks)):
        step = pos[i] - pos[i - 1]
        lo, hi = max(0, i - 6), min(len(ks) - 1, i + 6)
        course = pos[hi] - pos[lo]
        nc = np.linalg.norm(course)
        along = float(step @ course / nc) if nc > 1e-6 else 0.0
        dist = float(np.linalg.norm(step))
        gdiff = float(np.linalg.norm(cam_g[ks[i]] - cam_b[ks[i]]))
        if gdiff > 1e-3:
            differs += 1
        back = nc > 1e-6 and along < -0.25 * max(dist, 1e-9) and dist > 1e-4
        if back:
            backs.append(i)
        lines.append((times[i], int(flip[ks[i]]), int(frame[ks[i]]), dist, along, gdiff, back))
    print(f'{len(backs)} steps against the course; {differs} frames where guest memory at stage B holds another camera')
    shown = 0
    for t, fa, fr, dist, along, gdiff, back in lines:
        if back and shown < a.list:
            shown += 1
            print(f'  {t:9.3f} s  flip {fa} (rhi {fr}): step {dist:9.3f}, along course {along:+9.3f}'
                  f'{f"; guest at B differs by {gdiff:.3f}" if gdiff > 1e-3 else ""}  BACK')
    if a.list and backs:
        i = backs[0]
        print('around the first:')
        for t, fa, fr, dist, along, gdiff, back in lines[max(0, i - 8): i + 6]:
            print(f'  {t:9.3f} s  flip {fa}: step {dist:9.3f} along {along:+9.3f}{"  BACK" if back else ""}')


if __name__ == '__main__':
    main()
