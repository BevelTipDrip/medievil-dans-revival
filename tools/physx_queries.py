"""physx_queries.py: summarise a GOW3_PHYSX_QUERY_STATS CSV (card research/patches/tooling/physx-queries.md).

    py -3.14 research/tools/physx_queries.py <physx-queries-*.csv> [--from S --to S] [--vs S S]
        [--kind scene_query|sound_post|...|all] [--thread main|workers|all|<name>]
        [--depth K] [--skip N] [--issuer] [--groups] [--top N] [--names DIR] [--image FILE] [--timeline]
        [--lag N] [--cpu-top N] [--no-slow] [--no-callers]

Windows are seconds since the stats started (the CSV's flip rows carry the clock; the run log's start line is
the same moment to within a second). One window gives:
- calls per frame per kind and thread class (main = the game thread, workers = every other thread), and the
  per-frame distribution (mean / p50 / p99 / max) from the frame rows; CSV v2: the query time per frame (outermost
  PhysX read lock to its unlock) and the natives' time;
- CSV v2: the game thread's query time by issuer group (audio, character movement, spring arm, Blueprint traces,
  foliage / particle / skeletal physics, other; from the 01.02 research data's names), and every thread's CPU ms per
  second;
- CSV v2: the slow-frame table: the median frames, the slowest 1% and 0.1% by flip interval, side by side: frame
  time, the game thread's query calls / ms (by issuer group, from the per-frame caller rows), workers' query ms,
  sound posts / emitter / decal spawns and their callers, and the CPU per thread in the seconds those frames are in.
  --lag N pairs the flip interval ending at flip f with the game thread's work of frame f - N (the game thread
  runs ahead of the flips it feeds; the correlation for lag 0 and 1 is printed);
- the top callers by calls per frame (and ms per frame), frames symbolised where research data exists (01.02:
  function starts, hand names, UClass virtuals, source-path areas, Blueprint natives; 01.00: Blueprint natives and
  a prologue heuristic). A frame not right after a call instruction is marked '?' (a stale frame-pointer link).
--vs S S adds a second window: both side by side with the ratio (e.g. calm vs wall swinging).
--depth K groups scene-query chains by their first K frames (default: all); --skip N drops the first N frames
(PhysX's own NpScene / SceneQuery frames); --issuer groups by the first frame outside PhysX (needs the 01.02 area
data); --groups groups callers by issuer group. --timeline prints calls (and ms) per frame per second.
Version 1 CSVs (counts only) are read too.
"""
import argparse, bisect, collections, csv, importlib.util, math, pickle, re, statistics, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NAMES_DIR = ROOT / 'research-data' / 'sv-hunt-20261125' / 'analysis'
IMAGES = ROOT / 'research-data' / 'fname-research-20261122'
KINDS_V1 = ['scene_query', 'FindPathToLocationSynchronously', 'FindPathToActorSynchronously', 'MoveToLocation',
            'MoveToActor']
EVENT_KINDS = ['sound_post', 'particle_spawn', 'decal_spawn']
# Issuer groups for scene-query chains, by the frames' labels (Symbols.label); the first rule matching any frame
# wins, in this order.
GROUP_RULES = [
    ('audio', lambda l: 'AkAudio' in l),
    ('spring arm', lambda l: ('SpringArmComponent' in l and '~' not in l) or 'ComputeCameraSimple' in l),
    ('character movement', lambda l: 'CharacterMovementComponent' in l),
    ('Blueprint traces', lambda l: 'Blueprint VM' in l or l.startswith('exec ') or 'KismetSystemLibrary' in l),
    ('foliage / particle / skeletal physics',
     lambda l: any(k in l for k in ('Foliage', 'Particle', 'PhysicalAnimation', 'BodySetup', 'SkeletalMesh',
                                    'Destructible'))),
]
GROUPS = [g for g, _ in GROUP_RULES] + ['other']


class Data:
    """meta, threads, flips [(frame, s)], frames [(frame, thread, calls per kind, query ns, native ns)],
    keys {id: (thread, kind, calls, ns, caller)}, chains [(second, thread, kind, calls, ns, caller, key id)],
    fkeys [(frame, key id, calls, ns)], cpu [(second, tid, name, ms, interval ms)]."""

    def __init__(self, path):
        self.meta, self.threads, self.flips, self.frames, self.keys, self.fkeys, self.cpu = {}, {}, [], [], {}, [], []
        counts, chains = [], []
        with open(path, newline='') as f:
            for row in csv.reader(f):
                if not row or row[0].startswith('#'):
                    continue
                t = row[0]
                if t == 'count':
                    counts.append((int(row[1]), int(row[2]), int(row[3]), int(row[4])))
                elif t == 'fkey':
                    self.fkeys.append((int(row[1]), int(row[2]), int(row[3]), int(row[4])))
                elif t == 'key':
                    self.keys[int(row[1])] = (int(row[2]), row[3], int(row[4]), int(row[5]), row[6])
                elif t == 'frame':
                    n = len(self.kinds)
                    calls = [int(x) for x in row[3:3 + n]]
                    rest = row[3 + n:]
                    self.frames.append((int(row[1]), int(row[2]), calls, int(rest[0]) if rest else 0,
                                        int(rest[1]) if len(rest) > 1 else 0))
                elif t == 'cpu':
                    self.cpu.append((int(row[1]), int(row[2]), row[3], float(row[4]), float(row[5])))
                elif t == 'meta':
                    self.meta[row[1]] = row[2:] if row[1] == 'kinds' else ','.join(row[2:])
                elif t == 'thread':
                    self.threads[int(row[1])] = dict(tid=int(row[2]), name=row[3], lost=int(row[4]),
                                                     unmatched=int(row[5]) if len(row) > 5 else 0,
                                                     detail_lost=int(row[6]) if len(row) > 6 else 0)
                elif t == 'flip':
                    self.flips.append((int(row[1]), int(row[2]) / 1e9))
                elif t == 'chain':  # pre-release v1 layout
                    chains.append((int(row[1]), int(row[2]), row[3], int(row[4]), int(row[5]), row[6], None))
        for second, key, calls, ns in counts:
            thread, kind, _, _, caller = self.keys[key]
            chains.append((second, thread, kind, calls, ns, caller, key))
        self.chains = chains
        self.flips.sort()
        self.flip_at = dict(self.flips)
        self.version = int(self.meta.get('version', '1'))

    @property
    def kinds(self):
        return self.meta.get('kinds') or KINDS_V1

    def is_main(self, thread):
        return self.threads.get(thread, {}).get('name') == 'main'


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
        self.labelled = bool(self.starts) and not self.heuristic
        self.group_cache = {}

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

    def label(self, a):
        f = self.func(a) if self.starts else None
        if f is None:
            return ''
        return self.names.get(f) or (f'exec {self.natives[f]}' if f in self.natives else '') or self.area(f)

    def name(self, a):
        if a == 0xffffffff:
            return 'outside the image'
        f = self.func(a) if self.starts else None
        mark = '' if self.after_call(a) else ' ?'
        if f is None:
            return f'{a:#x}{mark}'
        label = self.label(a)
        h = '~' if self.heuristic else ''
        return f'{a:#x} ({h}fn {f:#x}+{a - f:#x}{": " + label if label else ""}){mark}'

    def group(self, kind, caller):
        """The issuer group of a scene-query chain (other kinds: the kind)."""
        if kind != 'scene_query':
            return kind
        g = self.group_cache.get(caller)
        if g is None:
            g = 'other' if self.labelled else 'unlabelled (no 01.02 data)'
            if self.labelled:
                labels = [self.label(int(x, 16)) for x in caller.split()]
                for name, rule in GROUP_RULES:
                    if any(rule(l) for l in labels):
                        g = name
                        break
            self.group_cache[caller] = g
        return g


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
    in_win = [f for f, t in data.flips if lo <= t < hi]
    s0, s1 = int(lo), int(hi) if hi == int(hi) else int(hi) + 1
    whole = [f for f, t in data.flips if s0 <= t < s1]
    return set(in_win), max(len(whole), 1), s0, s1


def group_key(sym, kind, key, a):
    if kind != 'scene_query':
        return key
    if a.groups:
        return sym.group(kind, key)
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
    in_win, nframes, s0, s1 = window(data, lo, hi)
    kinds = data.kinds
    per_kind = collections.defaultdict(lambda: collections.defaultdict(list))  # kind -> class -> per-frame counts
    totals = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    qns = collections.defaultdict(collections.Counter)  # class -> frame -> query ns
    nns = collections.defaultdict(collections.Counter)
    for frame, t, calls, query_ns, native_ns in data.frames:
        if frame not in in_win:
            continue
        cls = 'main' if data.is_main(t) else 'workers'
        for k, c in enumerate(calls):
            totals[kinds[k]][cls][frame] += c
        qns[cls][frame] += query_ns
        nns[cls][frame] += native_ns
    for k in kinds:
        for cls in ('main', 'workers'):
            per_kind[k][cls] = [totals[k][cls].get(f, 0) for f in in_win]
    query_ms = {cls: [qns[cls].get(f, 0) / 1e6 for f in in_win] for cls in ('main', 'workers')}
    native_ms = {cls: [nns[cls].get(f, 0) / 1e6 for f in in_win] for cls in ('main', 'workers')}
    groups, ns, issuer_ns, issuer_calls = collections.Counter(), collections.Counter(), collections.Counter(), collections.Counter()
    gthreads = collections.defaultdict(collections.Counter)
    for second, t, kind, calls, nsum, key, _ in data.chains:
        if not (s0 <= second < s1):
            continue
        if kind == 'scene_query' and data.is_main(t):
            g = sym.group(kind, key)
            issuer_ns[g] += nsum
            issuer_calls[g] += calls
        if (a.kind != 'all' and kind != a.kind) or not thread_class(data.threads, t, a.thread):
            continue
        g = (kind, group_key(sym, kind, key, a))
        groups[g] += calls
        ns[g] += nsum
        gthreads[g][data.threads.get(t, {}).get('name', '?')] += calls
    return dict(frames=len(in_win), chain_frames=nframes, seconds=(s0, s1), per_kind=per_kind, groups=groups,
                ns=ns, threads=gthreads, query_ms=query_ms, native_ms=native_ms, issuer_ns=issuer_ns,
                issuer_calls=issuer_calls, cpu=cpu_window(data, s0, s1))


def cpu_window(data, s0, s1):
    """(tid, name) -> CPU ms per second over whole seconds [s0, s1); the seconds sampled."""
    ms, seconds = collections.Counter(), {}
    for second, tid, name, cpu_ms, interval_ms in data.cpu:
        if s0 <= second < s1:
            ms[(tid, name)] += cpu_ms
            seconds[second] = interval_ms
    span = sum(seconds.values()) / 1000.0
    return {k: v / span for k, v in ms.items()} if span else {}


def cpu_seconds(data, seconds):
    """Per-thread CPU ms per second over the given set of seconds."""
    ms, spans = collections.Counter(), {}
    for second, tid, name, cpu_ms, interval_ms in data.cpu:
        if second in seconds:
            ms[(tid, name)] += cpu_ms
            spans[second] = interval_ms
    span = sum(spans.values()) / 1000.0
    return {k: v / span for k, v in ms.items()} if span else {}


def dist(xs, fmt='d'):
    if not xs:
        return 'no frames'
    s = sorted(xs)
    p = lambda q: s[min(len(s) - 1, int(q * len(s)))]
    if fmt == 'd':
        return f'mean {statistics.fmean(s):8.1f}  p50 {p(0.5):6d}  p99 {p(0.99):6d}  max {s[-1]:6d}'
    return f'mean {statistics.fmean(s):8.3f}  p50 {p(0.5):6.3f}  p99 {p(0.99):6.3f}  max {s[-1]:6.3f}'


def print_window(label, w, lo, hi, data):
    print(f'== {label}: {lo:g}-{hi:g} s, {w["frames"]} frames ({w["frames"] / max(hi - lo, 1e-9):.0f} FPS); '
          f'chains over whole seconds {w["seconds"][0]}-{w["seconds"][1]} ({w["chain_frames"]} frames)')
    for k in data.kinds:
        for cls in ('main', 'workers'):
            xs = w['per_kind'][k][cls]
            if any(xs):
                print(f'  {k:32s} {cls:8s} per frame: {dist(xs)}')
    gate = ('ak_reverb_lookup', 'ak_reverb_skip_tick', 'ak_reverb_skip_time')  # GOW3_AK_REVERB_GATE's outcomes
    if all(k in data.kinds for k in gate):
        sums = [sum(sum(w['per_kind'][k][cls]) for cls in ('main', 'workers')) for k in gate]
        if sum(sums):
            frames = max(w['frames'], 1)
            print(f'  {"Wwise reverb gate":32s} per frame: {sums[0] / frames:.2f} lookups run, {sums[1] / frames:.2f} '
                  f'skipped (tick off, R1a), {sums[2] / frames:.2f} skipped (< 1/60 s, R1b): '
                  f'{100.0 * (sums[1] + sums[2]) / sum(sums):.1f}% skipped')
    if data.version >= 2:
        for cls in ('main', 'workers'):
            if any(w['query_ms'][cls]):
                print(f'  {"scene query ms":32s} {cls:8s} per frame: {dist(w["query_ms"][cls], "f")}')
        for cls in ('main', 'workers'):
            if any(w['native_ms'][cls]):
                print(f'  {"Blueprint native ms":32s} {cls:8s} per frame: {dist(w["native_ms"][cls], "f")}')


def print_issuers(w1, w2):
    print('== game thread scene queries by issuer group (calls per frame, ms per frame' +
          (', vs window, ratio of ms' if w2 else '') + ')')
    keys = sorted(set(w1['issuer_calls']) | (set(w2['issuer_calls']) if w2 else set()),
                  key=lambda g: -w1['issuer_ns'][g])
    for g in keys:
        line = f'  {g:40s} {w1["issuer_calls"][g] / w1["chain_frames"]:8.1f} {w1["issuer_ns"][g] / w1["chain_frames"] / 1e6:8.3f} ms'
        if w2:
            m1 = w1['issuer_ns'][g] / w1['chain_frames']
            m2 = w2['issuer_ns'][g] / w2['chain_frames']
            line += (f'   {w2["issuer_calls"][g] / w2["chain_frames"]:8.1f} {m2 / 1e6:8.3f} ms'
                     f' {(m2 / m1) if m1 else float("inf"):6.2f}x')
        print(line)


def print_cpu(w1, w2, top):
    if not w1['cpu'] and not (w2 and w2['cpu']):
        return
    print(f'== CPU ms per second per thread (top {top}' + (', vs window, ratio' if w2 else '') + ')')
    c1, c2 = w1['cpu'], (w2['cpu'] if w2 else {})
    keys = sorted(set(c1) | set(c2), key=lambda k: -max(c1.get(k, 0), c2.get(k, 0)))
    for k in keys[:top]:
        line = f'  {k[1][:36]:36s} {k[0]:>7d} {c1.get(k, 0):8.1f}'
        if w2:
            a, b = c1.get(k, 0), c2.get(k, 0)
            line += f' {b:8.1f} {(b / a) if a else float("inf"):6.2f}x'
        print(line)
    t1, t2 = sum(c1.values()), sum(c2.values())
    print(f'  {"all threads":36s} {"":>7s} {t1:8.1f}' + (f' {t2:8.1f} {(t2 / t1) if t1 else float("inf"):6.2f}x' if w2 else '')
          + '   (1000 = one core busy)')


def pearson(xs, ys):
    if len(xs) < 3:
        return float('nan')
    mx, my = statistics.fmean(xs), statistics.fmean(ys)
    sx = math.sqrt(sum((x - mx) ** 2 for x in xs))
    sy = math.sqrt(sum((y - my) ** 2 for y in ys))
    return sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / (sx * sy) if sx and sy else float('nan')


def slow_table(data, sym, lo, hi, a):
    """The median frames vs the slowest 1% / 0.1% of the window by flip interval."""
    kinds = data.kinds
    times = {}
    for f, t in data.flips:
        if lo <= t < hi and f - 1 in data.flip_at:
            times[f] = (t - data.flip_at[f - 1]) * 1000.0
    if len(times) < 20:
        print('== slow frames: too few frames in the window')
        return
    per = collections.defaultdict(lambda: dict(main_calls=0, main_ms=0.0, worker_ms=0.0, native_ms=0.0,
                                               events=collections.Counter()))
    for frame, t, calls, query_ns, native_ns in data.frames:
        p = per[frame]
        if data.is_main(t):
            p['main_calls'] += calls[0]
            p['main_ms'] += query_ns / 1e6
        else:
            p['worker_ms'] += query_ns / 1e6
        p['native_ms'] += native_ns / 1e6
        for k in EVENT_KINDS:
            if k in kinds:
                p['events'][k] += calls[kinds.index(k)]
    detail = collections.defaultdict(list)
    for frame, key, calls, ns in data.fkeys:
        detail[frame].append((key, calls, ns))
    order = sorted(times, key=times.get)
    n = len(order)
    pick = lambda q0, q1: order[int(q0 * n):max(int(q1 * n), int(q0 * n) + 1)]
    sets = [('median (p45-p55)', pick(0.45, 0.55)), ('slowest 1%', pick(0.99, 1.0)), ('slowest 0.1%', pick(0.999, 1.0))]
    print(f'== slow frames vs median frames ({lo:g}-{hi:g} s; frame time = flip interval; game-thread work of '
          f'frame f - {a.lag}; per frame)')
    # The lag: correlation of the flip interval with the game thread's query time at lag 0 and 1.
    for lag in (0, 1):
        xs = [times[f] for f in order if f - lag in per]
        ys = [per[f - lag]['main_ms'] for f in order if f - lag in per]
        print(f'   correlation frame time vs game-thread query ms, lag {lag}: {pearson(xs, ys):.2f}' +
              (' (used)' if lag == a.lag else ''))
    lag = a.lag
    cols = []
    for label, frames in sets:
        work = [f - lag for f in frames]
        got = [per[f] for f in work if f in per]
        c = dict(label=label, n=len(frames), ms=statistics.fmean(times[f] for f in frames),
                 max=max(times[f] for f in frames))
        div = max(len(frames), 1)
        c['main_calls'] = sum(p['main_calls'] for p in got) / div
        c['main_ms'] = sum(p['main_ms'] for p in got) / div
        c['worker_ms'] = sum(p['worker_ms'] for p in got) / div
        c['native_ms'] = sum(p['native_ms'] for p in got) / div
        for k in EVENT_KINDS:
            c[k] = sum(p['events'][k] for p in got) / div
        covered = [f for f in work if f in detail]
        c['covered'] = len(covered)
        g_ms, callers = collections.Counter(), collections.Counter()
        for f in covered:
            for key, calls, ns in detail[f]:
                thread, kind, _, _, caller = data.keys[key]
                if kind == 'scene_query':
                    g_ms[sym.group(kind, caller)] += ns / 1e6
                else:
                    callers[(kind, caller)] += calls
        cov = max(len(covered), 1)
        c['groups'] = {g: v / cov for g, v in g_ms.items()}
        c['callers'] = {k: v / cov for k, v in callers.items()}
        c['seconds'] = {int(data.flip_at[f]) for f in frames}
        c['cpu'] = cpu_seconds(data, c['seconds'])
        cols.append(c)
    print(f'  {"":58s}' + ''.join(f'{c["label"]:>18s}' for c in cols))
    row = lambda name, vals, fmt: print(f'  {name[:58]:58s}' + ''.join(f'{v:{fmt}}' for v in vals))
    row('frames', [c['n'] for c in cols], '18d')
    row('frame time ms (mean)', [c['ms'] for c in cols], '18.2f')
    row('frame time ms (max)', [c['max'] for c in cols], '18.2f')
    row('game thread scene queries', [c['main_calls'] for c in cols], '18.1f')
    row('game thread query ms', [c['main_ms'] for c in cols], '18.3f')
    row('workers query ms', [c['worker_ms'] for c in cols], '18.3f')
    row('Blueprint native ms (all threads)', [c['native_ms'] for c in cols], '18.3f')
    for k in EVENT_KINDS:
        row(f'{k.replace("_", " ")}s (all threads)', [c[k] for c in cols], '18.2f')
    row('frames with per-caller rows', [c['covered'] for c in cols], '18d')
    groups = [g for g in GROUPS + ['unlabelled (no 01.02 data)'] if any(g in c['groups'] for c in cols)]
    for g in groups:
        row(f'  query ms: {g}', [c['groups'].get(g, 0.0) for c in cols], '18.3f')
    callers = collections.Counter()
    for c in cols:
        for k, v in c['callers'].items():
            callers[k] = max(callers[k], v)
    if callers:
        print('  event / path native callers (calls per frame, frames with per-caller rows):')
        for k, _ in callers.most_common(a.top):
            base, _, via = k[1].partition(' via=')
            row(f'    {via or k[0]} <- {base}', [c['callers'].get(k, 0.0) for c in cols], '18.2f')
    if any(c['cpu'] for c in cols):
        print(f'  CPU ms per second in the seconds holding those frames (top {a.cpu_top} threads):')
        allk = collections.Counter()
        for c in cols:
            for k, v in c['cpu'].items():
                allk[k] = max(allk[k], v)
        for k, _ in allk.most_common(a.cpu_top):
            row(f'    {k[1][:34]} ({k[0]})', [c['cpu'].get(k, 0.0) for c in cols], '18.1f')
        row('    all threads', [sum(c['cpu'].values()) for c in cols], '18.1f')
    print('  (the median column\'s seconds hold slow frames too: CPU per second blurs single frames; per-caller rows '
          'cover every 10th frame and the slowest 3% per 2,000 frames)')


def chain_lines(sym, kind, key):
    if kind != 'scene_query' or not re.fullmatch(r'(0x[0-9a-f]+ ?)+', key):
        return [key]
    return [sym.name(int(x, 16)) for x in key.split()]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('csv')
    ap.add_argument('--from', dest='lo', type=float, default=0.0)
    ap.add_argument('--to', dest='hi', type=float, default=1e12)
    ap.add_argument('--vs', nargs=2, type=float, metavar=('FROM', 'TO'))
    ap.add_argument('--kind', default='all')
    ap.add_argument('--thread', default='all', help='main, workers, all or a thread name')
    ap.add_argument('--depth', type=int, default=0)
    ap.add_argument('--skip', type=int, default=0)
    ap.add_argument('--issuer', action='store_true')
    ap.add_argument('--groups', action='store_true', help='group scene-query callers by issuer group')
    ap.add_argument('--top', type=int, default=25)
    ap.add_argument('--names', default=str(NAMES_DIR))
    ap.add_argument('--image')
    ap.add_argument('--timeline', action='store_true')
    ap.add_argument('--lag', type=int, default=0, help='slow-frame table: game-thread frame = flip frame - LAG')
    ap.add_argument('--cpu-top', type=int, default=16)
    ap.add_argument('--no-slow', action='store_true')
    ap.add_argument('--no-callers', action='store_true')
    a = ap.parse_args()
    data = Data(a.csv)
    if a.kind != 'all' and a.kind not in data.kinds:
        ap.error(f'--kind: one of all, {", ".join(data.kinds)}')
    build = data.meta.get('build', '?')
    image = a.image or str(IMAGES / f'image_{build.replace(".", "")}.bin')
    sym = Symbols(build, a.names, image)
    span = data.flips[-1][1] if data.flips else 0
    lost = sum(t['lost'] for t in data.threads.values())
    unmatched = sum(t['unmatched'] for t in data.threads.values())
    print(f'{a.csv}: CSV v{data.version}, game build {build}, depth {data.meta.get("depth")}, {len(data.flips)} frames '
          f'over {span:.0f} s, {len(data.threads)} querying threads, {lost} calls lost to full tables'
          + (f', {unmatched} unmatched unlocks, {len({c[1] for c in data.cpu})} threads with CPU rows'
             if data.version >= 2 else '') + '; symbols: '
          + ('01.02 research data' if sym.labelled else
             'image natives + prologue heuristic' if sym.image is not None else 'none (offsets only)'))
    hi = min(a.hi, span + 1)
    w1 = summarise(data, sym, a.lo, hi, a)
    print_window('window', w1, a.lo, hi, data)
    w2 = None
    if a.vs:
        w2 = summarise(data, sym, a.vs[0], a.vs[1], a)
        print_window('vs', w2, a.vs[0], a.vs[1], data)
    if data.version >= 2:
        print_issuers(w1, w2)
        print_cpu(w1, w2, a.cpu_top)
        if not a.no_slow:
            slow_table(data, sym, a.lo, hi, a)
            if a.vs:
                slow_table(data, sym, a.vs[0], a.vs[1], a)
    if a.timeline:
        print('== calls (and query ms) per frame by second (chain rows, kind %s, thread %s)' % (a.kind, a.thread))
        fps = collections.Counter(int(t) for f, t in data.flips)
        per, per_ns = collections.Counter(), collections.Counter()
        for second, t, kind, calls, nsum, key, _ in data.chains:
            if (a.kind == 'all' or kind == a.kind) and thread_class(data.threads, t, a.thread):
                per[second] += calls
                per_ns[second] += nsum
        for s in sorted(per):
            if a.lo <= s < hi:
                print(f'  {s:6d} s  {fps[s]:4d} frames  {per[s] / max(fps[s], 1):9.1f} calls/frame'
                      + (f'  {per_ns[s] / max(fps[s], 1) / 1e6:7.3f} ms/frame' if data.version >= 2 else ''))
    if a.no_callers:
        return
    print(f'== top {a.top} caller groups (calls per frame{", vs window, ratio" if w2 else ""}; kind; threads; '
          f'time; frames: return address first)')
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
        extra = ''
        if nsum and calls:
            extra = f', {nsum / calls / 1000:.2f} us a call, {w1["ns"][g] / w1["chain_frames"] / 1e6:.3f} ms/frame'
        print(f'{line}  {g[0]}; {", ".join(n for n, _ in tnames)}{extra}')
        for i, frame in enumerate(chain_lines(sym, g[0], g[1])):
            print(f'{"":14s}{"#" + str(i):>4s} {frame}')


if __name__ == '__main__':
    main()
