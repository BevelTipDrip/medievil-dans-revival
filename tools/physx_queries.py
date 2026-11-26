"""physx_queries.py: summarise a GOW3_PHYSX_QUERY_STATS CSV (card research/patches/tooling/physx-queries.md).

    py -3.14 research/tools/physx_queries.py <physx-queries-*.csv> [--from S --to S] [--vs S S]
        [--kind scene_query|FindPathToLocationSynchronously|...|all] [--thread main|workers|all|<name>]
        [--depth K] [--skip N] [--issuer] [--top N] [--names DIR] [--image FILE] [--timeline]

Windows are seconds since the stats started (the CSV's flip rows carry the clock; the run log's start line is
the same moment to within a second). One window gives:
- calls per frame per kind and thread class (main = the game thread, workers = every other thread), and the
  per-frame distribution (mean / p50 / p99 / max) from the frame rows;
- the top caller chains by calls per frame, frames symbolised where research data exists (01.02: function starts,
  hand names, UClass virtuals, source-path areas, Blueprint natives; 01.00: Blueprint natives and a prologue
  heuristic). A frame not right after a call instruction is marked '?' (a stale frame-pointer link).
--vs S S adds a second window: both side by side with the ratio (e.g. calm vs wall swinging).
--depth K groups scene-query chains by their first K frames (default: all); --skip N drops the first N frames
(PhysX's own NpScene / SceneQuery frames); --issuer groups by the first frame outside PhysX (needs the 01.02 area
data). --timeline prints calls per frame per second for the chosen kind / thread.
"""
import argparse, bisect, collections, csv, importlib.util, os, pickle, statistics, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NAMES_DIR = ROOT / 'research-data' / 'sv-hunt-20261125' / 'analysis'
IMAGES = ROOT / 'research-data' / 'fname-research-20261122'
KINDS = ['scene_query', 'FindPathToLocationSynchronously', 'FindPathToActorSynchronously', 'MoveToLocation',
         'MoveToActor']


def load(path):
    """meta, threads, flips [(frame, s)], frames [(frame, thread, calls per kind)],
    chains [(second, thread, kind, calls, ns, caller)] (count rows joined with their key rows)."""
    meta, threads, flips, frames, chains, keys, counts = {}, {}, [], [], [], {}, []
    with open(path, newline='') as f:
        for row in csv.reader(f):
            if row and row[0] == 'key':
                keys[int(row[1])] = (int(row[2]), row[3], row[6])
                continue
            if row and row[0] == 'count':
                counts.append((int(row[1]), int(row[2]), int(row[3]), int(row[4])))
                continue
            if not row or row[0].startswith('#'):
                continue
            t = row[0]
            if t == 'meta':
                meta[row[1]] = row[2:] if row[1] == 'kinds' else row[2]
            elif t == 'thread':
                threads[int(row[1])] = dict(tid=int(row[2]), name=row[3], lost=int(row[4]))
            elif t == 'flip':
                flips.append((int(row[1]), int(row[2]) / 1e9))
            elif t == 'frame':
                frames.append((int(row[1]), int(row[2]), [int(x) for x in row[3:]]))
            elif t == 'chain':
                chains.append((int(row[1]), int(row[2]), row[3], int(row[4]), int(row[5]), row[6]))
    for second, key, calls, ns in counts:
        thread, kind, caller = keys[key]
        chains.append((second, thread, kind, calls, ns, caller))
    flips.sort()
    return meta, threads, flips, frames, chains


class Symbols:
    """Names for eboot image offsets from whatever research data exists."""

    def __init__(self, build, names_dir, image_path):
        self.starts, self.names, self.areas, self.owner, self.canchors, self.panchors = [], {}, [], {}, [], []
        self.natives, self.image, self.heuristic = {}, None, False
        if names_dir and build == '01.02' and (Path(names_dir) / 'eimg102.pickle').exists():
            st = pickle.loads((Path(names_dir) / 'eimg102.pickle').read_bytes())
            self.starts = st['starts']
            self.image = st['image']
            spec = importlib.util.spec_from_file_location('pq_names', Path(names_dir) / 'names.py')
            mod = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(mod)
            self.names, self.areas = mod.NAMES, getattr(mod, 'AREAS', [])
            cm = Path(names_dir) / 'classmap102.pickle'
            if cm.exists():
                d = pickle.loads(cm.read_bytes())
                self.owner, self.canchors = d['owner'], d['anchors']
            pm = Path(names_dir) / 'pathmap102.pickle'
            if pm.exists():
                self.panchors = sorted(pickle.loads(pm.read_bytes()))
        if self.image is None and image_path and Path(image_path).exists():
            self.image = Path(image_path).read_bytes()
        if self.image is not None:
            if not self.starts:
                self.heuristic = True
                self.starts = self.prologues()
            self.natives = self.scan_natives()
        self.ckeys = [a[0] for a in self.canchors]
        self.pkeys = [a[0] for a in self.panchors]

    def prologues(self):
        """Function starts guessed as 16-byte aligned `push rbp; mov rbp, rsp` (no FDE data)."""
        img, out, pos = self.image, [], 0
        while True:
            i = img.find(b'\x55\x48\x89\xe5', pos, 0x3c00000)
            if i < 0:
                return out
            if i % 16 == 0:
                out.append(i)
            pos = i + 1

    def scan_natives(self):
        """FNameNativePtrPair {name, exec} entries: exec thunk start -> Blueprint function name."""
        img, out = self.image, {}
        try:
            import numpy as np
            q = np.frombuffer(img[:len(img) // 8 * 8], dtype='<u8')
            hits = np.nonzero((q[1:] < 0x3c00000) & (q[1:] >= 0x400000) & (q[:-1] < len(img)) & (q[:-1] >= 0x3c00000))[0]
            pairs = ((int(q[i]), int(q[i + 1])) for i in hits)
        except ImportError:
            pairs = (struct.unpack_from('<QQ', img, a) for a in range(0x4c00000, len(img) - 16, 8))
        for name, exe in pairs:
            if img[exe:exe + 4] != b'\x55\x48\x89\xe5' or not (0x400000 <= exe < 0x3c00000) or name >= len(img):
                continue
            end = img.find(b'\0', name, name + 80)
            s = img[name:end] if end > name + 2 else b''
            if s and s.isascii() and (chr(s[0]).isalpha() or s[0] == 95) and all(c == 95 or chr(c).isalnum() for c in s):
                out.setdefault(exe, s.decode())
        return out

    def func(self, a):
        i = bisect.bisect_right(self.starts, a) - 1
        return self.starts[i] if i >= 0 else None

    def after_call(self, r):
        img = self.image
        if img is None or r < 7 or r >= len(img):
            return True
        if img[r - 5] == 0xe8:
            return True
        for back, mods in ((2, (3,)), (3, (1,)), (4, (1,)), (6, (0, 2)), (7, (2,))):
            if img[r - back] == 0xff and (img[r - back + 1] >> 3) & 7 == 2 and img[r - back + 1] >> 6 in mods:
                return True
        return False

    def area(self, f):
        for lo, hi, name in self.areas:
            if lo <= f < hi:
                return name.split(' [')[0]
        own = self.owner.get(f)
        if own:
            return f'{own[0][3].replace("/Script/", "")}:{own[0][0]}::virt[{own[0][1]}]'
        cands = []
        i = bisect.bisect_right(self.ckeys, f)
        b = self.canchors[i - 1] if i > 0 else None
        a = self.canchors[i] if i < len(self.ckeys) else None
        if b and a and (b[2] == a[2] or b[1] == a[1]):
            cands.append((0 if b[2] == a[2] else min(f - b[0], a[0] - f),
                          f'{b[1].replace("/Script/", "")}:{b[2]}' + ('' if b[2] == a[2] else f'~{a[2]}')))
        j = bisect.bisect_right(self.pkeys, f)
        pb = self.panchors[j - 1] if j > 0 else None
        pa = self.panchors[j] if j < len(self.pkeys) else None
        if pb and pa and short_path(pb[1]) == short_path(pa[1]):
            p = short_path(pb[1])
            cands.append((0 if p == 'PhysX' else min(f - pb[0], pa[0] - f), p))
        return min(cands)[1] if cands else ''

    def is_physx(self, a):
        f = self.func(a)
        return f is not None and (self.area(f) == 'PhysX' or f in (0x319c9c0,))

    def name(self, a):
        if a == 0xffffffff:
            return 'outside the image'
        f = self.func(a) if self.starts else None
        mark = '' if self.after_call(a) else ' ?'
        if f is None:
            return f'{a:#x}{mark}'
        label = self.names.get(f) or (f'exec {self.natives[f]}' if f in self.natives else '') or self.area(f)
        h = '~' if self.heuristic else ''
        return f'{a:#x} ({h}fn {f:#x}+{a - f:#x}{": " + label if label else ""}){mark}'


def short_path(p):
    p = p.replace('\\', '/')
    if 'PhysX' in p or 'PxShared' in p or 'APEX' in p:
        return 'PhysX'
    for k in ('/Source/Runtime/', '/Source/', 'ThirdParty/', 'Plugins/'):
        if k in p:
            p = p.split(k, 1)[1]
    return '/'.join(p.split('/')[:2])


def thread_class(threads, index, want):
    name = threads.get(index, {}).get('name', '?')
    if want == 'all':
        return True
    if want == 'main':
        return name == 'main'
    if want == 'workers':
        return name != 'main'
    return name == want


def window(data, lo, hi):
    meta, threads, flips, frames, chains = data
    in_win = [f for f, t in flips if lo <= t < hi]
    s0, s1 = int(lo), int(hi) if hi == int(hi) else int(hi) + 1
    whole = [f for f, t in flips if s0 <= t < s1]
    return set(in_win), max(len(whole), 1), s0, s1


def group_key(sym, kind, key, a):
    if kind != 'scene_query':
        return key
    frames = [int(x, 16) for x in key.split()]
    if a.issuer and sym.starts:
        rest = [x for x in frames if not sym.is_physx(x)]
        frames = rest[:max(a.depth or 1, 1)] if rest else frames[-1:]
    else:
        frames = frames[a.skip:]
        if a.depth:
            frames = frames[:a.depth]
    return ' '.join(f'{x:#x}' for x in frames)


def summarise(data, sym, lo, hi, a):
    meta, threads, flips, frames, chains = data
    in_win, nframes, s0, s1 = window(data, lo, hi)
    per_kind = collections.defaultdict(lambda: collections.defaultdict(list))  # kind -> class -> per-frame counts
    totals = collections.defaultdict(lambda: collections.defaultdict(lambda: collections.Counter()))
    for frame, t, calls in frames:
        if frame not in in_win:
            continue
        cls = 'main' if threads.get(t, {}).get('name') == 'main' else 'workers'
        for k, c in enumerate(calls):
            totals[KINDS[k]][cls][frame] += c
    for k in KINDS:
        for cls in ('main', 'workers'):
            per_kind[k][cls] = [totals[k][cls].get(f, 0) for f in in_win]
    groups = collections.Counter()
    ns = collections.Counter()
    gthreads = collections.defaultdict(collections.Counter)
    for second, t, kind, calls, nsum, key in chains:
        if not (s0 <= second < s1) or (a.kind != 'all' and kind != a.kind) or not thread_class(threads, t, a.thread):
            continue
        g = (kind, group_key(sym, kind, key, a))
        groups[g] += calls
        ns[g] += nsum
        gthreads[g][threads.get(t, {}).get('name', '?')] += calls
    return dict(frames=len(in_win), chain_frames=nframes, seconds=(s0, s1), per_kind=per_kind, groups=groups,
                ns=ns, threads=gthreads)


def dist(xs):
    if not xs:
        return 'no frames'
    s = sorted(xs)
    p = lambda q: s[min(len(s) - 1, int(q * len(s)))]
    return f'mean {statistics.fmean(s):8.1f}  p50 {p(0.5):6d}  p99 {p(0.99):6d}  max {s[-1]:6d}'


def print_window(label, w, lo, hi):
    print(f'== {label}: {lo:g}-{hi:g} s, {w["frames"]} frames ({w["frames"] / max(hi - lo, 1e-9):.0f} FPS); '
          f'chains over whole seconds {w["seconds"][0]}-{w["seconds"][1]} ({w["chain_frames"]} frames)')
    for k in KINDS:
        for cls in ('main', 'workers'):
            xs = w['per_kind'][k][cls]
            if any(xs):
                print(f'  {k:32s} {cls:8s} per frame: {dist(xs)}')


def chain_lines(sym, kind, key):
    if kind != 'scene_query':
        return [key]
    return [sym.name(int(x, 16)) for x in key.split()]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('csv')
    ap.add_argument('--from', dest='lo', type=float, default=0.0)
    ap.add_argument('--to', dest='hi', type=float, default=1e12)
    ap.add_argument('--vs', nargs=2, type=float, metavar=('FROM', 'TO'))
    ap.add_argument('--kind', default='all', choices=['all'] + KINDS)
    ap.add_argument('--thread', default='all', help='main, workers, all or a thread name')
    ap.add_argument('--depth', type=int, default=0)
    ap.add_argument('--skip', type=int, default=0)
    ap.add_argument('--issuer', action='store_true')
    ap.add_argument('--top', type=int, default=25)
    ap.add_argument('--names', default=str(NAMES_DIR))
    ap.add_argument('--image')
    ap.add_argument('--timeline', action='store_true')
    a = ap.parse_args()
    data = load(a.csv)
    meta, threads, flips, frames, chains = data
    build = meta.get('build', '?')
    image = a.image or str(IMAGES / f'image_{build.replace(".", "")}.bin')
    sym = Symbols(build, a.names, image)
    span = flips[-1][1] if flips else 0
    lost = sum(t['lost'] for t in threads.values())
    print(f'{a.csv}: game build {build}, depth {meta.get("depth")}, {len(flips)} frames over {span:.0f} s, '
          f'{len(threads)} threads, {lost} calls lost to full tables; symbols: '
          + ('01.02 research data' if sym.starts and not sym.heuristic else
             'image natives + prologue heuristic' if sym.image is not None else 'none (offsets only)'))
    hi = min(a.hi, span + 1)
    w1 = summarise(data, sym, a.lo, hi, a)
    print_window('window', w1, a.lo, hi)
    w2 = None
    if a.vs:
        w2 = summarise(data, sym, a.vs[0], a.vs[1], a)
        print_window('vs', w2, a.vs[0], a.vs[1])
    if a.timeline:
        print('== calls per frame by second (chain rows, kind %s, thread %s)' % (a.kind, a.thread))
        fps = collections.Counter(int(t) for f, t in flips)
        per = collections.Counter()
        for second, t, kind, calls, nsum, key in chains:
            if (a.kind == 'all' or kind == a.kind) and thread_class(threads, t, a.thread):
                per[second] += calls
        for s in sorted(per):
            if a.lo <= s < hi:
                print(f'  {s:6d} s  {fps[s]:4d} frames  {per[s] / max(fps[s], 1):9.1f} calls/frame')
    print(f'== top {a.top} caller groups (calls per frame{", vs window, ratio" if w2 else ""}; kind; threads; frames: '
          f'return address first)')
    keys = sorted(set(w1['groups']) | (set(w2['groups']) if w2 else set()),
                  key=lambda g: -max(w1['groups'][g] / w1['chain_frames'],
                                     (w2['groups'][g] / w2['chain_frames']) if w2 else 0))
    for g in keys[:a.top]:
        c1 = w1['groups'][g] / w1['chain_frames']
        line = f'{c1:9.2f}'
        if w2:
            c2 = w2['groups'][g] / w2['chain_frames']
            line += f' {c2:9.2f} {(c2 / c1) if c1 else float("inf"):6.2f}x'
        calls = w1['groups'][g] + (w2['groups'][g] if w2 else 0)
        nsum = w1['ns'][g] + (w2['ns'][g] if w2 else 0)
        tnames = (w1['threads'][g] + (w2['threads'][g] if w2 else collections.Counter())).most_common(3)
        extra = f', {nsum / calls / 1000:.1f} us a call' if nsum and calls else ''
        print(f'{line}  {g[0]}; {", ".join(n for n, _ in tnames)}{extra}')
        for i, frame in enumerate(chain_lines(sym, g[0], g[1])):
            print(f'{"":14s}{"#" + str(i):>4s} {frame}')


if __name__ == '__main__':
    main()
