"""The camera's step per frame against the game's own frame time, from GOW3_STALE_DETECT's View buffers (issue #5).

    py -3.14 research/tools/camera_cadence.py <flip-trace-....csv> [--from S] [--to S] [--rows N]

Needs <trace>-views.bin (GOW3_STALE_DETECT=1 or 2, dev build, a temporal upscaler or the frame map on).
Per presented frame (present order):
- game dt: the change of UE4's View.GameTime (byte 2120; RealTime 2124; the previous frame's at 2072 / 2076): the
  DeltaTime the game advanced this frame by (located 2026-12-02: correlation 0.955 with the frame intervals);
- the camera: yaw / pitch step (degrees) from TranslatedWorldToView (byte 128, no TAA jitter) and the position step
  from WorldToClip (byte 64);
- our present gap, the game's submit gap and our stages' gaps (ms): stage A reaching the flip (irq), stage B's
  present recorded (queued), the release to the present; the first that alternates names the gate (the research,
  2026-12-02: two-frame bursts in stage B reached the game's frame starts through the 2-frame leads).
Then, over the frames where the camera turns (|yaw step| above --min-yaw):
- odd / even frame averages of the yaw step, game dt and present gap (a 2:1 alternation shows as a ratio far from 1);
- the variation (std / mean) of each;
- the yaw step's correlation with the game dt of the same frame and of the frames before (which dt it follows).
"""
import argparse
import csv
import os
from collections import defaultdict

import numpy as np

OFF_GAME_TIME, OFF_REAL_TIME, OFF_WORLD_TO_CLIP, OFF_TRANSLATED_WORLD_TO_VIEW = 2120, 2124, 64, 128


def read_views(path):
    with open(path, 'rb') as f:
        if f.read(9) != b'GOW3VIEW1':
            raise SystemExit(f'{path}: not a View file')
        size = int(np.frombuffer(f.read(4), np.uint32)[0])
        data = f.read()
    rec = 24 + 2 * size
    n = len(data) // rec
    arr = np.frombuffer(data[:n * rec], np.uint8).reshape(n, rec)
    flip = arr[:, :8].copy().view(np.int64).ravel()
    bound = arr[:, 24:24 + size]
    return flip, bound


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('trace')
    ap.add_argument('--from', dest='t0', type=float, default=0.0)
    ap.add_argument('--to', dest='t1', type=float, default=1e9)
    ap.add_argument('--rows', type=int, default=24, help='sample rows printed from the turning stretch')
    ap.add_argument('--min-yaw', type=float, default=0.02, help='degrees per frame counted as turning')
    ap.add_argument('--width', type=float, default=3840.0, help='output width in pixels for the screen-motion columns')
    ap.add_argument('--pans', action='store_true', help='find each steady pan and report its pixel steadiness')
    ap.add_argument('--min-pan', type=float, default=3.0, help='--pans: shortest pan in seconds')
    ap.add_argument('--trim', type=float, default=1.0, help='--pans: seconds dropped at each end of a pan')
    ap.add_argument('--worst', type=int, default=6, help='--pans: worst frames listed per pan')
    ap.add_argument('--pan-log', help='research/tools/mouse_pan.py log: analyse each constant-rate burst on its own')
    ap.add_argument('--presentmon', help='--pans: a PresentMon CSV recorded with --qpc_time (presentmon-capture.ps1 '
                    '-Qpc) during the trace: on-screen speed from the displayed times instead of our present returns')
    ap.add_argument('--qpc-hz', type=float, default=1e7, help='QueryPerformanceFrequency for --presentmon (10 MHz)')
    a = ap.parse_args()
    if a.pan_log:
        start_ns = None
        for r in csv.reader(open(a.trace, newline='')):
            if len(r) >= 3 and r[0] == 'start':
                start_ns = int(r[2])
                break
        bursts, on = [], None
        for r in csv.DictReader(open(a.pan_log, newline='')):
            if r['event'] == 'start':
                on = int(r['qpc_ns'])
            elif r['event'] == 'stop' and on is not None:
                bursts.append(((on - start_ns) / 1e9, (int(r['qpc_ns']) - start_ns) / 1e9, r['rate_x']))
                on = None
        for t0, t1, rate in bursts:
            if t1 < 0:
                continue  # a burst before this trace (the script ran across launches)
            print(f'=== mouse_pan burst {t0:.2f}-{t1:.2f} s (trace time), {rate} counts/s: the middle (first 0.5 s skipped)')
            run(a, t0 + 0.5, t1 - 0.1)
        return
    run(a, a.t0, a.t1)


def run(a, t_from, t_to):

    flip, bound = read_views(os.path.splitext(a.trace)[0] + '-views.bin')
    a = argparse.Namespace(**{**vars(a), 't0': t_from, 't1': t_to})
    st = defaultdict(dict)
    for r in csv.reader(open(a.trace, newline='')):
        if len(r) >= 3 and r[0] not in ('stage', 'start', 'wall'):
            st[int(r[1])].setdefault(r[0], int(r[2]))
    kmap = {int(f): k for k, f in enumerate(flip)}
    F = sorted((f for f in kmap if all(s in st[f] for s in ('presented', 'submit', 'irq', 'queued', 'release'))
                and a.t0 <= st[f]['presented'] / 1e9 <= a.t1), key=lambda f: st[f]['presented'])
    if len(F) < 10:
        print('too few frames with View buffers in the window')
        return
    t = np.array([st[f]['presented'] for f in F]) / 1e9
    fl = np.stack([np.frombuffer(bytes(bound[kmap[f]]), np.float32) for f in F]).astype(np.float64)
    game = fl[:, OFF_GAME_TIME // 4]
    real = fl[:, OFF_REAL_TIME // 4]
    m = fl[:, OFF_WORLD_TO_CLIP // 4: OFF_WORLD_TO_CLIP // 4 + 16].reshape(-1, 4, 4)
    # The camera's direction from TranslatedWorldToView (byte 128, a rotation: no TAA jitter; WorldToClip's
    # projection carries the jitter, a 14-frame cycle of +-0.02 deg zigzag in the yaw: the 2026-12-02 research).
    # UE's view space looks down +Z: the world direction that maps to (0, 0, 1) is the matrix's third column.
    v = fl[:, OFF_TRANSLATED_WORLD_TO_VIEW // 4: OFF_TRANSLATED_WORLD_TO_VIEW // 4 + 16].reshape(-1, 4, 4)
    fwd = v[:, :3, 2].copy()
    fwd /= np.linalg.norm(fwd, axis=1, keepdims=True)
    yaw = np.degrees(np.unwrap(np.arctan2(fwd[:, 1], fwd[:, 0])))
    pitch = np.degrees(np.arcsin(np.clip(fwd[:, 2], -1, 1)))
    pos = []
    for M in m:
        A = M[:3, [0, 1, 3]].T
        try:
            pos.append(np.linalg.solve(A, -M[3, [0, 1, 3]]))
        except np.linalg.LinAlgError:
            pos.append([np.nan] * 3)
    pos = np.array(pos)
    dt = np.diff(game) * 1000
    drt = np.diff(real) * 1000
    dyaw = np.diff(yaw)
    dpitch = np.diff(pitch)
    dpos = np.linalg.norm(np.diff(pos, axis=0), axis=1)
    # On-screen motion in output pixels (--width): where the screen centre's point was on the previous frame, from
    # UE4's ClipToPrevClip (byte 1824, row vectors; the game's own motion-vector matrix: rotation and movement),
    # for distant scenery (device z 0: reversed infinite Z) and a point 10 m away (z = near plane / 1000 cm).
    # Positive: the picture moves right. px / degree at the centre from the projection (ViewToClip[0][0] at 384).
    c2p = fl[:, 1824 // 4: 1824 // 4 + 16].reshape(-1, 4, 4)
    near = fl[:, 2112 // 4]
    half = a.width / 2.0

    def screen_px(z):
        p = np.zeros((len(c2p), 4))
        p[:, 2] = z
        p[:, 3] = 1.0
        prev = np.einsum('ni,nij->nj', p, c2p)
        return -(prev[:, 0] / prev[:, 3]) * half

    px_inf = screen_px(np.zeros(len(c2p)))[1:]
    px_10m = screen_px(near / 1000.0)[1:]
    px_per_deg = float(np.median(fl[:, 384 // 4])) * half * np.pi / 180.0
    pgap = np.diff(np.array([st[f]['presented'] for f in F])) / 1e6
    sgap = np.diff(np.array([st[f]['submit'] for f in F])) / 1e6
    gaps = {s: np.diff(np.array([st[f][s] for f in F])) / 1e6 for s in ('irq', 'queued', 'release')}
    tt = t[1:]
    if a.pans:
        # The turn in pixels at the screen centre from the yaw (TranslatedWorldToView: no TAA jitter) and the
        # projection (ViewToClip[0][0]): half * P00 * tan(step).
        p00 = fl[1:, 384 // 4]
        px_yaw = half * p00 * np.tan(np.radians(dyaw))
        dgap = None
        if a.presentmon:
            shown = displayed_ns(a, st, F)
            dgap = np.diff(shown) / 1e6  # nan where a frame has no displayed time (dropped or not matched)
        pans(a, tt, dyaw, px_yaw, px_10m, dt, sgap, pgap, dgap)
        return
    turning = (np.abs(dyaw) > a.min_yaw) & (np.abs(dyaw) < 30) & (dt > 0) & (dt < 200)
    idx = np.where(turning)[0]
    print(f'{len(F)} frames in the window, {len(idx)} turning (|yaw step| > {a.min_yaw} deg)')
    if len(idx) < 8:
        return
    i0 = idx[len(idx) // 3]
    print(f'screen: {a.width} px wide, {px_per_deg:.1f} px per degree of yaw at the centre')
    print(f'{"t s":>8} {"game dt":>8} {"real dt":>8} {"yaw":>7} {"pitch":>7} {"move":>7} {"inf px":>7} '
          f'{"10m px":>7} {"present":>8} {"submit":>7}')
    for i in range(i0, min(i0 + a.rows, len(dt))):
        print(f'{tt[i]:8.3f} {dt[i]:8.2f} {drt[i]:8.2f} {dyaw[i]:+7.3f} {dpitch[i]:+7.3f} {dpos[i]:7.2f} '
              f'{px_inf[i]:+7.1f} {px_10m[i]:+7.1f} {pgap[i]:8.2f} {sgap[i]:7.2f}')

    def oddeven(x):
        x = np.abs(x[idx])
        e, o = x[0::2].mean(), x[1::2].mean()
        return e, o, max(e, o) / max(min(e, o), 1e-9), x.std() / max(x.mean(), 1e-9)

    print('over the turning frames:      even    odd   ratio  variation')
    for name, x in (('yaw step (deg)', dyaw), ('screen px, far', px_inf), ('screen px, 10 m', px_10m),
                    ('game dt (ms)', dt), ('real dt (ms)', drt),
                    ('submit gap (ms)', sgap), ('stage A irq gap', gaps['irq']),
                    ('stage B queued gap', gaps['queued']), ('release gap (ms)', gaps['release']),
                    ('present gap (ms)', pgap)):
        e, o, r, cv = oddeven(x)
        print(f'  {name:18s} {e:8.3f} {o:7.3f} {r:6.2f} {cv:9.2f}')
    yv = np.abs(dyaw)
    print('yaw step against the game dt of the same frame (0) and of earlier frames (1, 2, ...):')
    out = []
    for lag in range(0, 5):
        sel = idx[idx >= lag]
        if len(sel) > 8 and np.std(dt[sel - lag]) > 0:
            out.append(f'{lag}: {np.corrcoef(yv[sel], dt[sel - lag])[0, 1]:+.2f}')
    print('  ' + '   '.join(out))


def rolling_median(x, n):
    pad = n // 2
    xp = np.pad(x, pad, mode='edge')
    return np.median(np.lib.stride_tricks.sliding_window_view(xp, n), axis=1)


def displayed_ns(a, st, F):
    """Each frame's displayed time (trace ns) from a PresentMon CSV recorded with --qpc_time: the PresentMon present
    whose CPU start is the last one at or before our 'presented' stamp (within 3 ms), CPU start + msUntilDisplayed.
    The trace's 'start' row is steady_clock ns (QueryPerformanceCounter on Windows), so QPC ticks / --qpc-hz line up.
    NaN for frames PresentMon reports dropped or does not match."""
    start_ns = None
    for r in csv.reader(open(a.trace, newline='')):
        if len(r) >= 3 and r[0] == 'start':
            start_ns = int(r[2])
            break
    rows = list(csv.DictReader(open(a.presentmon, newline='', encoding='utf-8-sig')))
    tcol = next((c for c in rows[0] if 'qpc' in c.lower()), 'TimeInSeconds')
    starts, until = [], []
    for r in rows:
        if r.get('Dropped', '0') not in ('0', '') or r.get('msUntilDisplayed', 'NA') in ('', 'NA'):
            continue
        starts.append(float(r[tcol]) * 1e9 / a.qpc_hz - start_ns)
        until.append(float(r['msUntilDisplayed']) * 1e6)
    order = np.argsort(starts)
    starts, until = np.array(starts)[order], np.array(until)[order]
    ours = np.array([st[f]['presented'] for f in F], dtype=np.float64)
    # The nearest PresentMon present on either side: with NVIDIA's DXGI present layer the DXGI present starts
    # 0.005-0.1 ms after our vkQueuePresentKHR returned (run 2026-12-04 23:29), elsewhere it may start before.
    hi = np.clip(np.searchsorted(starts, ours), 0, len(starts) - 1)
    lo = np.clip(hi - 1, 0, len(starts) - 1)
    k = np.where(np.abs(starts[lo] - ours) <= np.abs(starts[hi] - ours), lo, hi)
    gap = starts[k] - ours
    ok = np.abs(gap) < 1e6  # within 1 ms (frames at 237 FPS are 4.2 ms apart)
    _, first = np.unique(k[ok], return_index=True)  # one trace frame per PresentMon present
    keep = np.zeros(len(ours), bool)
    keep[np.where(ok)[0][first]] = True
    shown = np.where(keep, starts[k] + until[k], np.nan)
    print(f'PresentMon ({tcol}): {len(starts)} displayed presents; {int(keep.sum())} of {len(F)} trace frames matched '
          f'(its CPU start {np.median(gap[keep]) / 1e6:+.3f} ms from our present stamp, median)' if keep.any() else
          'PresentMon: no frame matched (recorded with --qpc_time? the same run?)')
    return shown


def pans(a, tt, dyaw, px_yaw, px_10m, dt, sgap, pgap, dgap=None):
    """Each steady pan on its own (--pans): stretches where the camera turns (|yaw step| > --min-yaw, up to 3 still
    frames bridged) lasting --min-pan seconds or more, the first and last --trim seconds dropped (speeding up and
    slowing down). Per pan, in output pixels (--width) at the screen centre: the step per frame, its change from the
    frame before (what the eye sees as judder), and its distance from the local speed (a 15-frame median)."""
    moving = np.abs(dyaw) > a.min_yaw
    segs, start, end, still = [], None, None, 0
    for i, mv in enumerate(moving):
        if mv and start is not None and np.sign(dyaw[i]) != np.sign(dyaw[end]):
            segs.append((start, end))  # a reversal (left to right) ends a pan: its still frames are not a skip
            start = None
        if mv:
            if start is None:
                start = i
            end, still = i, 0
        elif start is not None:
            still += 1
            if still > 3:
                segs.append((start, end))
                start = None
    if start is not None:
        segs.append((start, end))
    segs = [(s, e) for s, e in segs if tt[e] - tt[s] >= a.min_pan]
    print(f'{len(segs)} pans of {a.min_pan:g} s or more (|yaw step| > {a.min_yaw} deg; {a.trim:g} s trimmed at each '
          f'end); screen {a.width:g} px wide, pixels at the centre')
    refresh = float(np.median(pgap[(pgap > 2) & (pgap < 100)])) if np.any((pgap > 2) & (pgap < 100)) else 0.0
    for n, (s, e) in enumerate(segs, 1):
        sel = np.where((tt >= tt[s] + a.trim) & (tt <= tt[e] - a.trim))[0]
        sel = sel[(sel >= s) & (sel <= e)]
        if len(sel) < 20:
            continue
        x = np.abs(px_yaw[sel])
        med = rolling_median(x, 15)
        off = x - med
        rel = np.abs(off) / np.maximum(med, 1e-9)
        jump = np.abs(np.diff(x))
        g, r, p = dt[sel], sgap[sel], pgap[sel]
        print(f'\n=== pan {n}: {tt[sel[0]]:.2f}-{tt[sel[-1]]:.2f} s, {len(sel)} frames, '
              f'{np.median(x):.2f} px a frame ({np.median(x) / max(np.median(g), 1e-9) * 1000:.0f} px/s), '
              f'{np.median(np.abs(dyaw[sel])):.4f} deg a frame')
        print(f'  step change frame to frame (px): median {np.median(jump):.3f}  p99 {np.percentile(jump, 99):.3f}  '
              f'max {jump.max():.3f}')
        print(f'  off the local speed: median {np.median(rel) * 100:.2f} %  p99 {np.percentile(rel, 99) * 100:.2f} %  '
              f'max {rel.max() * 100:.2f} %;  frames > 5 %: {int((rel > 0.05).sum())},  > 1 px: '
              f'{int((np.abs(off) > 1).sum())}')
        x10 = np.abs(px_10m[sel])
        print(f'  motion vectors, point 10 m away (turn + slide): median {np.median(x10):.2f} px, change frame to '
              f'frame p99 {np.percentile(np.abs(np.diff(x10)), 99):.3f}, max {np.abs(np.diff(x10)).max():.3f}')
        print(f'  game dt (ms, what the camera moved by): {np.percentile(g, 1):.3f} .. {np.percentile(g, 99):.3f} '
              f'(p1..p99), max {g.max():.3f};  game submit gap (measured; View.RealTime follows DeltaTime): '
              f'{np.percentile(r, 1):.3f} .. '
              f'{np.percentile(r, 99):.3f}, max {r.max():.3f}')
        if refresh:
            odd = int((np.abs(p - refresh) > 0.5 * refresh).sum())
            print(f'  presents: median {refresh:.3f} ms, p1..p99 {np.percentile(p, 1):.3f} .. {np.percentile(p, 99):.3f}, '
                  f'max {p.max():.3f}; {odd} more than 50 % off the median')
        # On-screen speed (VRR: each frame is shown when presented, so the picture moved this step over this frame's
        # display gap; on a fixed refresh the gaps are equal and this matches the step columns). design-dt-bank-vrr.md.
        # Our present returns carry ~+-0.2 ms of their own noise (2.6 % p99 at 60 Hz Fifo on an even display): at
        # 237 FPS use PresentMon's displayed times (--presentmon).
        for label, gap in (('present gap', p),) + ((('displayed gap (PresentMon)', dgap[sel]),) if dgap is not None else ()):
            ok = np.isfinite(gap) & (gap > 0.5)
            if ok.sum() <= 20:
                print(f'  {label}: too few frames')
                continue
            v = x[ok] / gap[ok]
            vmed = rolling_median(v, 15)
            vrel = np.abs(v - vmed) / np.maximum(vmed, 1e-9)
            vjump = np.abs(np.diff(v)) / np.maximum(vmed[1:], 1e-9)
            mis = np.abs(g[ok] - gap[ok]) / gap[ok]
            print(f'  on-screen speed (px / {label}, {int(ok.sum())} frames): median {np.median(v):.3f} px/ms;  change '
                  f'frame to frame p99 {np.percentile(vjump, 99) * 100:.2f} %, max {vjump.max() * 100:.2f} %;  off the '
                  f'local speed p99 {np.percentile(vrel, 99) * 100:.2f} %, frames > 5 %: {int((vrel > 0.05).sum())}')
            gg, pp = g[ok], gap[ok]
            corr = [f'{np.corrcoef(gg[:len(gg) - k], pp[k:])[0, 1]:+.2f}' if np.std(gg) > 0 and np.std(pp) > 0 else 'n/a'
                    for k in range(0, 4)]
            print(f'    {label} p1..p99 {np.percentile(pp, 1):.3f} .. {np.percentile(pp, 99):.3f} ms; game dt against it: '
                  f'median {np.median(mis) * 100:.2f} % apart, p99 {np.percentile(mis, 99) * 100:.2f} %; correlation '
                  f'of game dt with the gap 0 / 1 / 2 / 3 frames later: {" / ".join(corr)}')
        worst = sel[np.argsort(-rel)[:a.worst]]
        if a.worst:
            print('  worst frames:  t s       px    local   game dt   submit  present')
            for i in sorted(worst):
                j = int(np.where(sel == i)[0][0])
                print(f'          {tt[i]:9.3f} {x[j]:7.2f} {med[j]:7.2f} {dt[i]:8.3f} {sgap[i]:8.3f} {pgap[i]:8.3f}')


if __name__ == '__main__':
    main()
