#!/usr/bin/env python3
"""Summary of a Steam Deck system trace (research/tools/deck-trace.sh: trace-cmd text, zstd).

    py -3.14 deck_trace.py NAME.txt.zst [NAME.threads.txt] [--top N]

CPU: per thread of the game, time on a core, time spent runnable but waiting for one (after a wake-up, and after
being preempted), migrations; per logical CPU, who used it; for the main threads, how much of their run time the
other half of their physical core was busy (SMT pairs 0-1, 2-3, 4-5, 6-7 on the Deck's APU).
GPU: jobs per client (the game, gamescope), time from the job reaching the hardware queue to its completion, the
GPU's busy share and its idle gaps (one hardware ring: a job starts when the one before it is done).
Python 3.14 (compression.zstd)."""
import collections
import re
import sys
from compression import zstd

RX = re.compile(r'\s*(.+?)-(\d+)\s+\[(\d+)\]\s+\S+\s+(\d+)\.(\d+):\s+(\w+):\s*(.*)')
SW = re.compile(r'prev_comm=(.*?) prev_pid=(\d+) prev_prio=\d+ prev_state=(\S+) ==> next_comm=(.*?) next_pid=(\d+)')
WK = re.compile(r'comm=(.*?) pid=(\d+) prio=\d+ target_cpu=(\d+)')
FENCE = re.compile(r'fence=(\d+:\d+)')
CLIENT = re.compile(r'client_id:(\d+)')


def load(path, threads_path=None):
    game = {}
    if threads_path:
        for line in open(threads_path, encoding='utf-8', errors='replace'):
            tid, _, name = line.strip().partition(' ')
            if tid.isdigit():
                game[int(tid)] = name
    run = collections.Counter()        # tid -> ns on a CPU
    wake_wait = collections.defaultdict(list)   # tid -> ns from wake-up to running
    preempt_wait = collections.Counter()        # tid -> ns runnable after being switched out while runnable
    migrations = collections.Counter()
    names = {}
    on_cpu = {}                        # cpu -> (tid, since)
    woken = {}                         # tid -> ns of the wake-up
    preempted = {}                     # tid -> ns it was switched out still runnable
    cpu_use = collections.defaultdict(collections.Counter)  # cpu -> tid -> ns
    sibling_busy = collections.Counter()        # tid -> ns it ran while the SMT sibling ran something
    intervals = collections.defaultdict(list)   # cpu -> [(start, end, tid)]
    jobs = {}                          # fence -> dict(queue, run, done, client, by)
    vblanks = []
    t0 = t1 = None
    with zstd.open(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            m = RX.match(line)
            if not m:
                continue
            cpu = int(m.group(3))
            t = int(m.group(4)) * 1_000_000_000 + int(m.group(5).ljust(9, '0')[:9])
            event, rest = m.group(6), m.group(7)
            t0 = t if t0 is None else t0
            t1 = t
            if event == 'sched_switch':
                s = SW.search(rest)
                if not s:
                    continue
                prev, state, nxt = int(s.group(2)), s.group(3), int(s.group(5))
                names[prev], names[nxt] = s.group(1), s.group(4)
                if cpu in on_cpu and on_cpu[cpu][0] == prev and prev:
                    start = on_cpu[cpu][1]
                    run[prev] += t - start
                    cpu_use[cpu][prev] += t - start
                    intervals[cpu].append((start, t, prev))
                if prev and state.startswith('R'):
                    preempted[prev] = t
                on_cpu[cpu] = (nxt, t)
                if nxt:
                    if nxt in woken:
                        wake_wait[nxt].append(t - woken.pop(nxt))
                    if nxt in preempted:
                        preempt_wait[nxt] += t - preempted.pop(nxt)
            elif event == 'sched_wakeup':
                w = WK.search(rest)
                if w:
                    woken.setdefault(int(w.group(2)), t)
            elif event == 'sched_migrate_task':
                w = re.search(r'pid=(\d+)', rest)
                if w:
                    migrations[int(w.group(1))] += 1
            elif event in ('drm_sched_job_queue', 'drm_sched_job_run', 'drm_sched_job_done'):
                fm = FENCE.search(rest)
                if not fm:
                    continue
                job = jobs.setdefault(fm.group(1), {})
                key = event.rsplit('_', 1)[1]
                job.setdefault(key, t)
                cm = CLIENT.search(rest)
                if cm:
                    job['client'] = int(cm.group(1))
                if key == 'queue':
                    job['by'] = int(m.group(2))
            elif event == 'drm_vblank_event':
                vblanks.append(t)
    # SMT sibling overlap for every thread (pairs 0-1, 2-3, ...).
    for cpu, spans in intervals.items():
        other = intervals.get(cpu ^ 1, [])
        j = 0
        for start, end, tid in spans:
            while j < len(other) and other[j][1] <= start:
                j += 1
            k = j
            while k < len(other) and other[k][0] < end:
                sibling_busy[tid] += min(end, other[k][1]) - max(start, other[k][0])
                k += 1
    return dict(game=game, run=run, wake_wait=wake_wait, preempt_wait=preempt_wait, migrations=migrations,
                names=names, cpu_use=cpu_use, sibling_busy=sibling_busy, jobs=jobs, vblanks=vblanks,
                seconds=(t1 - t0) / 1e9, t0=t0, t1=t1)


def pct(values, q):
    values = sorted(values)
    return values[min(len(values) - 1, int(len(values) * q))] if values else 0


def report(d, top=22):
    sec = d['seconds']
    game, names = d['game'], d['names']
    print(f'{sec:.1f} s; the game has {len(game)} threads; {len(d["vblanks"]) / sec:.1f} vblanks a second')
    total_game = sum(v for tid, v in d['run'].items() if tid in game)
    total_all = sum(d['run'].values())
    print(f'CPU time: the game {total_game / sec / 1e7:.1f} % of one CPU ({total_game / sec / 8e7:.1f} % of the eight), '
          f'everything else {(total_all - total_game) / sec / 1e7:.1f} % of one CPU')
    print('\nThe game\'s threads (per second of trace):')
    print(f'{"thread":18s} {"run ms":>7s} {"waits":>6s} {"wake->run us: median / p99 / total ms":>38s} {"preempted ms":>13s} '
          f'{"migr":>5s} {"sibling busy":>13s}')
    rows = sorted(game, key=lambda tid: -d['run'].get(tid, 0))
    for tid in rows[:top]:
        w = d['wake_wait'].get(tid, [])
        r = d['run'].get(tid, 0)
        print(f'{game[tid]:18s} {r / sec / 1e6:7.1f} {len(w) / sec:6.0f} {pct(w, .5) / 1e3:14.0f} / {pct(w, .99) / 1e3:6.0f} / '
              f'{sum(w) / sec / 1e6:6.1f} {d["preempt_wait"].get(tid, 0) / sec / 1e6:13.1f} {d["migrations"].get(tid, 0) / sec:5.0f} '
              f'{100 * d["sibling_busy"].get(tid, 0) / r if r else 0:12.0f}%')
    print('\nOther processes\' busiest threads (run ms per second):')
    others = sorted((tid for tid in d['run'] if tid not in game), key=lambda tid: -d['run'][tid])
    print('  ' + ', '.join(f'{names.get(tid, "?")} {d["run"][tid] / sec / 1e6:.1f}' for tid in others[:14]))
    print('\nLogical CPUs: busy %, and the game threads that used each most (ms per second):')
    for cpu in sorted(d['cpu_use']):
        use = d['cpu_use'][cpu]
        busy = sum(use.values()) / sec / 1e7
        best = sorted(use, key=lambda tid: -use[tid])[:4]
        print(f'  cpu{cpu}: {busy:5.1f} %  ' + ', '.join(f'{game.get(tid, names.get(tid, "?"))} {use[tid] / sec / 1e6:.0f}'
                                                          for tid in best))
    # GPU jobs: one hardware ring, so a job executes from max(its hand-off, the previous job's end) to its end.
    jobs = [j for j in d['jobs'].values() if 'run' in j and 'done' in j]
    jobs.sort(key=lambda j: j['run'])
    game_clients = collections.Counter(j.get('client') for j in d['jobs'].values() if j.get('by') in game)
    game_client = game_clients.most_common(1)[0][0] if game_clients else None
    print(f'\nGPU: {len(jobs) / sec:.0f} jobs a second completed; the game is client {game_client}')
    busy = {True: 0, False: 0}
    count = {True: 0, False: 0}
    queue_wait = {True: [], False: []}
    exec_ns = {True: [], False: []}
    gaps = []
    prev_done = None
    for j in jobs:
        mine = j.get('client') == game_client
        start = j['run'] if prev_done is None else max(j['run'], prev_done)
        if prev_done is not None and j['run'] > prev_done:
            gaps.append(j['run'] - prev_done)
        busy[mine] += max(0, j['done'] - start)
        exec_ns[mine].append(max(0, j['done'] - start))
        count[mine] += 1
        if 'queue' in j:
            queue_wait[mine].append(j['run'] - j['queue'])
        prev_done = max(prev_done or 0, j['done'])
    for mine, label in ((True, 'the game'), (False, 'others (gamescope ...)')):
        e = exec_ns[mine]
        print(f'  {label:24s} {count[mine] / sec:5.0f} jobs/s, GPU busy {busy[mine] / sec / 1e7:5.1f} %, per job median '
              f'{pct(e, .5) / 1e6:.2f} ms p99 {pct(e, .99) / 1e6:.2f} ms; queued before the hardware: median '
              f'{pct(queue_wait[mine], .5) / 1e3:.0f} us p99 {pct(queue_wait[mine], .99) / 1e3:.0f} us')
    idle = sum(gaps)
    print(f'  GPU with a job on the hardware {(busy[True] + busy[False]) / sec / 1e7:.1f} % of the time; idle gaps '
          f'{len(gaps) / sec:.0f} a second, {idle / sec / 1e6:.0f} ms a second, median {pct(gaps, .5) / 1e6:.2f} ms, '
          f'p99 {pct(gaps, .99) / 1e6:.2f} ms')


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    threads = args[1] if len(args) > 1 else (args[0].replace('.txt.zst', '.threads.txt'))
    report(load(args[0], threads))
