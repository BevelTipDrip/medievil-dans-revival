"""Reads a GOW3_FRAME_ROWS file (user/logs/frame-stats/frame-stats-*.csv: one row per flip, written at exit)
and shows the slowest frames beside the run's medians: which counters grow in the slow ones.

    py -3.14 research/tools/frame_rows.py <file> [--by frame_us|stage_b_busy_us|<column>] [--top 20]
        [--from S] [--to S] [--columns a,b,c]

Times (--from / --to, the "t_s" column) are seconds since the trace start, the flip trace's clock (its
"start" row), so they line up with flip_*.py and etw_*.py output for the same run. Without --columns it
prints the columns whose value in at least one listed frame is over 3x the median and over a floor."""
import argparse
import csv
import statistics
import sys
from pathlib import Path


def read(path):
    meta, data = {}, []
    with open(path, newline='') as f:
        for line in f:
            if line.startswith('#'):
                name, *values = line[1:].strip().split(',')
                meta[name.strip()] = values
            else:
                data.append(line)
    rows = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(data)]
    return meta, rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('file', type=Path)
    ap.add_argument('--by', default='frame_us')
    ap.add_argument('--top', type=int, default=20)
    ap.add_argument('--from', dest='t0', type=float, default=None)
    ap.add_argument('--to', dest='t1', type=float, default=None)
    ap.add_argument('--columns', default='')
    a = ap.parse_args()
    meta, rows = read(a.file)
    if not rows:
        sys.exit('no rows')
    for r in rows:
        r['t_s'] = r['time_ns'] / 1e9
    sel = [r for r in rows if (a.t0 is None or r['t_s'] >= a.t0) and (a.t1 is None or r['t_s'] <= a.t1)]
    if not sel:
        sys.exit('no rows in that time range')
    names = [k for k in rows[0] if k not in ('time_ns', 'flip_arg', 't_s')]
    med = {k: statistics.median(r[k] for r in sel) for k in names}
    frames = sorted(r['frame_us'] for r in sel)
    pick = lambda q: frames[min(len(frames) - 1, int(len(frames) * q))]
    print(f'{a.file.name}: {len(rows)} rows, {len(sel)} selected ({sel[0]["t_s"]:.1f}-{sel[-1]["t_s"]:.1f} s); '
          f'frame median {pick(0.5) / 1e3:.2f} ms, p99 {pick(0.99) / 1e3:.2f}, p99.9 {pick(0.999) / 1e3:.2f}, '
          f'max {frames[-1] / 1e3:.2f}')
    top = sorted(sel, key=lambda r: r[a.by], reverse=True)[:a.top]
    if a.columns:
        cols = a.columns.split(',')
    else:
        floor = lambda k: 200 if k.endswith('_us') or k.endswith('_kib') else 3
        cols = [k for k in names if k != 'frame_us' and
                any(r[k] > max(3 * med[k], floor(k)) for r in top)]
    cols = ['frame_us'] + [c for c in cols if c != 'frame_us']
    width = {c: max(len(c), 7) for c in cols}
    print(f'{"t_s":>9} ' + ' '.join(f'{c:>{width[c]}}' for c in cols))
    print(f'{"median":>9} ' + ' '.join(f'{med[c]:>{width[c]}.0f}' for c in cols))
    for r in sorted(top, key=lambda r: r['t_s']):
        print(f'{r["t_s"]:>9.3f} ' + ' '.join(f'{r[c]:>{width[c]}}' for c in cols))


if __name__ == '__main__':
    main()
