"""Where the presents land in the display's refresh cycle, over a whole run (display lock, design-display-lock.md).

    py -3.14 research/tools/lock_phase.py <flip-trace-....csv> [--window 15] [--danger-ms 0.5]

Needs a flip trace from a run with GOW3_DISPLAY_LOCK=1 or 2 (the `vblank` rows: one per display vblank, from the
vblank thread's IDXGIOutput::WaitForVBlank). The refresh grid is fitted per block of 512 vblanks as in
gpu/shim/gow3_display_grid.h (vblank numbers, least squares, moved to the 5th percentile of the residuals). For each
present (its present_start row) the time to the next fitted vblank is computed. Per window:
- presents, and the time to the next vblank: median, 5th and 95th percentile (ms);
- danger: presents within --danger-ms of a vblank (either side): those can show a refresh early or late;
- drift: the median's change per minute (a locked run stays put; the exact-period pace slides ~0.5 us a frame).
Display lock's own rows (`lock_vblank`, the vblank each frame was aimed at) are counted when present.
"""
import argparse
import csv
import math
from collections import defaultdict


def fit(t):
    """Gow3DisplayGrid::Fit: (period, last) or None."""
    if len(t) < 64:
        return None
    d = [t[i] - t[i - 1] for i in range(1, len(t))]
    s = sorted(d)
    rough = s[len(s) // 2]
    if rough <= 0 or s[len(s) // 10] < rough * 0.5 or s[len(s) * 9 // 10] > rough * 1.5:
        return None
    n, k = [0.0], 0.0
    for x in d:
        k += max(1.0, round(x / rough))
        n.append(k)
    y = [x - t[0] for x in t]
    m = len(t)
    sn, sy = sum(n), sum(y)
    snn = sum(a * a for a in n)
    sny = sum(a * b for a, b in zip(n, y))
    den = m * snn - sn * sn
    if den <= 0:
        return None
    b = (m * sny - sn * sy) / den
    a = (sy - b * sn) / m
    res = sorted(yy - (a + b * nn) for nn, yy in zip(n, y))
    low = res[len(res) // 20]
    return b, t[0] + a + b * n[-1] + low


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('trace')
    ap.add_argument('--window', type=float, default=15.0, help='seconds per report line')
    ap.add_argument('--danger-ms', type=float, default=0.5)
    a = ap.parse_args()

    vbl, pres, locks = [], {}, 0
    for r in csv.reader(open(a.trace, newline='')):
        if len(r) < 3:
            continue
        if r[0] == 'vblank':
            vbl.append(int(r[2]))
        elif r[0] == 'present_start':
            pres.setdefault(int(r[1]), int(r[2]))
        elif r[0] == 'lock_vblank':
            locks += 1
    if len(vbl) < 64:
        raise SystemExit('no vblank rows: run with GOW3_DISPLAY_LOCK=1 or 2 and the frame timing trace on')
    # One grid per block of 512 vblanks (the thread keeps 512): each present uses its block's grid.
    grids = []
    for i in range(0, len(vbl), 512):
        block = vbl[max(0, i - 256): i + 512]
        g = fit(block)
        if g:
            grids.append((block[0], block[-1], g))
    print(f'{len(vbl)} vblanks, {len(grids)} grids fitted, {len(pres)} presents, {locks} display-locked releases')
    if grids:
        p0 = grids[len(grids) // 2][2][0]
        print(f'refresh: {1e9 / p0:.4f} Hz (period {p0 / 1e6:.5f} ms)')
    rows = defaultdict(list)
    gi = 0
    for fa, t in sorted(pres.items(), key=lambda kv: kv[1]):
        while gi + 1 < len(grids) and t > grids[gi][1]:
            gi += 1
        if not grids:
            break
        period, last = grids[gi][2]
        k = math.ceil((t - last) / period)
        to_next = (last + k * period - t) / 1e6
        rows[int(t / 1e9 // a.window)].append(to_next)
    period_ms = (grids[len(grids) // 2][2][0] / 1e6) if grids else 16.667
    print(f'{"t s":>6} {"presents":>8} {"to next vblank ms: p5":>22} {"median":>7} {"p95":>6} {"danger":>7}')
    prev = None
    for w in sorted(rows):
        v = sorted(rows[w])
        med = v[len(v) // 2]
        danger = sum(1 for x in v if x < a.danger_ms or x > period_ms - a.danger_ms)
        drift = '' if prev is None else f'  drift {(med - prev) / (a.window / 60):+.3f} ms/min'
        prev = med
        print(f'{w * a.window:6.0f} {len(v):8d} {v[len(v) // 20]:22.2f} {med:7.2f} {v[len(v) * 19 // 20]:6.2f} '
              f'{danger:7d}{drift}')


if __name__ == '__main__':
    main()
