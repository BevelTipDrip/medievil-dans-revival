#!/usr/bin/env python3
"""Patch map: one card per patch in patches/ (the knowledge base, C:/Users/Ty/MediEvil/kb), facts computed from git and the code,
lookups that need no reading of the big docs, and a check that keeps the cards true.

  py -3.14 tools/patchmap.py facts            recompute patches/_facts/ (git, code, docs)
  py -3.14 tools/patchmap.py index            rebuild patches/INDEX.md and TESTS.md
  py -3.14 tools/patchmap.py check [--list]   validate cards against the code (branch-aware); coverage gaps; the
                                              issue records (issues/*.md: front matter, id, state, cards, docs)
  py -3.14 tools/patchmap.py queue            write docs/queue.md from the issue records (generated, by state)
  py -3.14 tools/patchmap.py file <path>      patches touching a file (with their invariants)
  py -3.14 tools/patchmap.py switch <name>    a GOW3_* / perf_* / toggle: patch and code sites
  py -3.14 tools/patchmap.py commit <hash>    the patch a commit belongs to (commits: lists, Card: trailer)
  py -3.14 tools/patchmap.py test <id>        where a test ID (T-F6, N-30, Launch 14) is written up
  py -3.14 tools/patchmap.py show <id>        print a card
  py -3.14 tools/patchmap.py find <text>      search card titles and bodies
  py -3.14 tools/patchmap.py doc <file.md>    a doc's outline with anchors
  py -3.14 tools/patchmap.py area <area>      facts for one area (cards, commits by path)
  py -3.14 tools/patchmap.py at <file>:<line|symbol>   what the edit hook shows there (kb_hook.py); <file> alone:
                                              what reading the file shows
  py -3.14 tools/patchmap.py why <file>:<line>         git blame -> commit -> its card(s) and History lines
  py -3.14 tools/patchmap.py drift [--top N] [--all-commits]   cards whose functions changed after the card

Card format: patches/README.md. The code is read from KB_CODE_ROOT (default: the main checkout), the cards from
KB_DIR (default: the folder above this one). Python 3.8+, standard library only.
"""
import os
import re
import subprocess
import sys
import time
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kbfm  # noqa: E402
import kbindex  # noqa: E402

_HERE = os.path.dirname(os.path.abspath(__file__))
if os.path.isdir(os.path.join(kbindex.kb_dir(), 'patches')):
    # The knowledge base (branch `kb`, worktree C:/Users/Ty/MediEvil/kb, 2026-12-13): cards and docs next to this
    # tool (KB_DIR overrides); the code (git facts, code sites, switches) in the code checkout: KB_CODE_ROOT, else
    # the main one.
    KB = kbindex.kb_dir()
    ROOT = os.path.normpath(os.environ.get('KB_CODE_ROOT') or r'C:\Users\Ty\MediEvil\medievil_2019_pc_port')
    PATCHES = os.path.join(KB, 'patches')
    DOCS = os.path.join(KB, 'docs')
else:  # the old layout: research/tools inside the code repo
    ROOT = os.path.normpath(os.path.join(_HERE, '..', '..'))
    KB = os.path.join(ROOT, 'research')
    PATCHES = os.path.join(ROOT, 'research', 'patches')
    DOCS = os.path.join(ROOT, 'research', 'docs')
FACTS = os.path.join(PATCHES, '_facts')
UPSTREAM = 'upstream/main'
# Coverage (2026-12-13): code commits on every local branch count, except these and worktree-* / upstream/*.
NOT_COUNTED = ('main', 'kb')
CODE_DIRS = ('src', 'gpu', 'scripts', 'launcher', 'run.py', 'tests', 'patches', 'build.sh', 'CMakeLists.txt')
# Build-system switches (GOW3_BUILD, GOW3_PGO, GOW3_CPU_LEVEL, ...) are read as plain words in these.
BUILD_FILES = ('build.sh', '*CMakeLists.txt', '*.cmake', '*.ps1', '*.sh', 'run.py')
SKIP_DIRS = ('gpu/third_party/',)
DIGEST_MAX = 160
NEEDS_DIGEST = ('active', 'diagnostic', 'rejected')
MASS_EDIT = 50  # a knowledge-base commit touching more cards than this is a format pass, not a review (drift)

AREAS = {
    'memory': 'guest memory, pools, flexible/direct memory, region table (src/runtime_memory.c and friends)',
    'runtime': 'loader, HLE libraries, threads, locks, files, audio, input (src/ outside memory)',
    'stage-a': 'PM4 decode, Liverpool, command processing, stage A pacing (amdgpu/liverpool*, gow3_stage_a*)',
    'stage-b': 'draw recording, rasterizer, pipelines, descriptors, recorder, fences, drains',
    'caches': 'texture cache, buffer cache, readbacks, page tracking, uploads/downloads',
    'present': 'presentation, frame pacing, limiters, vblank, Reflex, VSync, overlay',
    'ue4': 'UE4 config overrides, eboot patches, game hooks, particles, render scale, boot resolution',
    'deck': 'Linux / Steam Deck specific code, build, launcher Deck preset, power and clocks',
    'launcher': 'launcher, settings, medievil.ini keys, run.py, packaging, build scripts',
    'tooling': 'diagnostics, tracing, capture, stats, research tools (no gameplay effect)',
}
STATUS = {
    'active': 'in the build; see defaults for whether it is on',
    'rejected': 'built and measured, not kept; code may remain behind a switch that is off',
    'reverted': 'code removed again',
    'superseded': 'replaced by another card (superseded_by)',
    'diagnostic': 'measurement or debug aid, no gameplay effect when off',
    'chore': 'small commits with no behaviour of their own (refactors, build fixes, comments)',
}
DEFAULTS = ('on', 'off', 'n/a', 'mixed')
LIST_KEYS = ('commits', 'files', 'symbols', 'switches', 'tests', 'docs', 'depends_on', 'conflicts_with',
             'supersedes', 'related')
REQUIRED = ('id', 'title', 'area', 'status', 'platforms', 'default_windows', 'default_deck', 'origin')
SECTIONS = ('What it does', 'Invariants', 'Interactions', 'Evidence', 'History and pitfalls')
ID_RE = re.compile(r'^[A-Za-z0-9][A-Za-z0-9.+_-]*$')
TEST_RES = [
    re.compile(r'\bT-[A-Za-z0-9][A-Za-z0-9.]*(?:-[A-Za-z0-9.]+)*'),
    re.compile(r'\bN-\d+\b'),
    re.compile(r'\b(?:[Ll]aunch(?:es)?|[Nn]ative run|[Pp]roton runs?|[Dd]eck run|[Rr]un) \d+(?:-\d+)?\b'),
]


def git(*args):
    out = subprocess.run(['git', '-C', ROOT] + list(args), capture_output=True, text=True,
                         encoding='utf-8', errors='replace')
    if out.returncode != 0:
        raise SystemExit('git %s failed: %s' % (' '.join(args), out.stderr.strip()))
    return out.stdout


def run_git(root, *args, **kw):
    """(returncode, stdout) of git in `root`; never raises on a git error (grep finding nothing is 1)."""
    out = subprocess.run(['git', '-C', root] + list(args), capture_output=True, text=True,
                         encoding='utf-8', errors='replace', **kw)
    return out.returncode, out.stdout


_BRANCHES = []


def local_branches():
    """Local branches of the code repo, newest commit first (cached)."""
    if not _BRANCHES:
        _BRANCHES.extend(git('for-each-ref', '--sort=-committerdate', '--format=%(refname:short)',
                             'refs/heads').split())
    return _BRANCHES


def counted_branch(b):
    return b not in NOT_COUNTED and not b.startswith(('worktree-', 'upstream/'))


def is_code_path(path):
    if any(path.startswith(s) for s in SKIP_DIRS):
        return False
    return any(path == d or path.startswith(d + '/') for d in CODE_DIRS)


# ---------------------------------------------------------------- facts

def facts():
    os.makedirs(FACTS, exist_ok=True)
    branches = [b for b in local_branches() if counted_branch(b)]
    member = defaultdict(set)
    for b in branches:
        for h in git('rev-list', '%s..%s' % (UPSTREAM, b)).split():
            member[h].add(b)
    log = git('log', '--all', '--name-only', '--format=\x01%H\x02%P\x02%ad\x02%s', '--date=short',
              '%s..deck-lab' % UPSTREAM, *['%s..%s' % (UPSTREAM, b) for b in branches if b != 'deck-lab'])
    seen = set()
    rows = []
    for block in log.split('\x01')[1:]:
        head, _, rest = block.partition('\n')
        h, parents, date, subject = head.split('\x02', 3)
        if h in seen or h not in member:
            continue
        seen.add(h)
        files = [f for f in rest.split('\n') if f.strip()]
        if len(parents.split()) > 1:
            kind = 'merge'
        elif any(is_code_path(f) for f in files):
            kind = 'code'
        else:
            kind = 'docs'
        bs = member[h]
        # lab is inside deck-lab: 'lab' = both, 'deck-lab' = Deck branch only, else the unmerged branches
        tag = 'lab' if 'lab' in bs else 'deck-lab' if 'deck-lab' in bs else ','.join(sorted(bs))
        rows.append((h[:10], date, kind, tag, subject.replace('\t', ' '), ';'.join(files)))
    rows.sort(key=lambda r: r[1])
    with open(os.path.join(FACTS, 'commits.tsv'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('# hash\tdate\tkind\tbranches\tsubject\tfiles  (generated by patchmap.py facts)\n')
        for r in rows:
            f.write('\t'.join(r) + '\n')

    # Switches: names in string literals of code files ("GOW3_X" or 'GOW3_X'), upstream's set for origin; names
    # only build scripts read (build.sh, CMakeLists.txt, *.ps1, ...: plain words there) as origin "build".
    here = switch_sites(None, r'''["']GOW3_[A-Z0-9_]+["']''', CODE_DIRS)
    up = switch_sites(UPSTREAM, r'''["']GOW3_[A-Z0-9_]+["']''', CODE_DIRS)
    built = switch_sites(None, 'GOW3_[A-Z0-9_]+', BUILD_FILES, word=True)
    with open(os.path.join(FACTS, 'switches.tsv'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('# name\torigin\tsites  (origin: upstream = also in %s; build = only build scripts read it; '
                'generated)\n' % UPSTREAM)
        for name in sorted(here):
            f.write('%s\t%s\t%s\n' % (name, 'upstream' if name in up else 'ours', ' '.join(here[name][:12])))
        for name in sorted(n for n in built if n not in here):
            f.write('%s\t%s\t%s\n' % (name, 'build', ' '.join(built[name][:12])))
        up_text = git('show', UPSTREAM + ':gpu/shim/gow3_toggles.h') + git(
            'show', UPSTREAM + ':scripts/graphics_options.py')
        for t in toggles():
            ours = not re.search(r'\b%s\b' % t[0].split(':')[1], up_text)
            f.write('%s\t%s\t%s\n' % (t[0], 'toggle' if ours else 'toggle-upstream', t[1]))
        for k in ini_keys():
            f.write('%s\t%s\t%s\n' % (k[0], 'ini-upstream' if "'%s'" % k[0] in up_text else 'ini', k[1]))

    # Doc headings with anchors (outline of every doc) and test IDs found in them.
    with open(os.path.join(FACTS, 'headings.tsv'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('# file\tline\tlevel\tanchor\theading  (generated)\n')
        for doc in doc_files():
            if doc.endswith('.md'):
                for line, level, anchor, text in headings(os.path.join(DOCS, doc)):
                    f.write('%s\t%d\t%d\t%s\t%s\n' % (doc, line, level, anchor, text))
    # Test write-ups: a heading naming a test ID, or a paragraph / bullet starting with a bold test ID.
    with open(os.path.join(FACTS, 'tests.tsv'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('# id\tfile\tline\tanchor (enclosing heading)\ttext  (generated)\n')
        for doc in doc_files():
            if doc.endswith('.md'):
                for tid, line, anchor, text in test_sites(os.path.join(DOCS, doc)):
                    f.write('%s\t%s\t%d\t%s\t%s\n' % (tid, doc, line, anchor, text))
    n_code = sum(1 for r in rows if r[2] == 'code')
    print('facts: %d commits (%d code), %d switches in code (%d ours, %d build only), %d toggles, %d ini keys -> %s'
          % (len(rows), n_code, len(here), sum(1 for n in here if n not in up),
             sum(1 for n in built if n not in here), len(toggles()), len(ini_keys()), FACTS))


def switch_sites(rev, pattern, paths, word=False):
    """{name: ['path:line', ...]} of `pattern` (ERE) in `paths` at `rev` (None: the working tree)."""
    args = ['grep', '-n', '-o', '-I', '-E'] + (['-w'] if word else []) + ['-e', pattern]
    if rev:
        args.append(rev)
    args += ['--'] + list(paths) + [':!gpu/third_party']
    _, out = run_git(ROOT, *args)
    sites = defaultdict(list)
    for line in out.splitlines():
        parts = line.split(':')
        if rev:
            parts = parts[1:]
        if len(parts) < 3:
            continue
        path, lineno, name = parts[0], parts[1], parts[-1].strip('"\'')
        if name.endswith('_'):
            continue
        sites[name].append('%s:%s' % (path, lineno))
    return sites


def toggles():
    path = os.path.join(ROOT, 'gpu', 'shim', 'gow3_toggles.h')
    out, ns = [], None
    with open(path, encoding='utf-8') as f:
        for i, line in enumerate(f, 1):
            m = re.match(r'\s*namespace (Gow3Toggle2?)\b', line)
            if m:
                ns = 'toggle2' if m.group(1) == 'Gow3Toggle2' else 'toggle'
            elif re.match(r'\s*namespace ', line):
                ns = None
            m = re.match(r'\s*([A-Z][A-Za-z0-9]+)\s*=\s*([0-9]+[uUlL]*(?:\s*<<\s*\d+)?)\s*,', line)
            if ns and m:
                out.append(('%s:%s' % (ns, m.group(1)), 'gpu/shim/gow3_toggles.h:%d' % i))
    return out


def ini_keys():
    path = os.path.join(ROOT, 'scripts', 'graphics_options.py')
    out, seen = [], set()
    with open(path, encoding='utf-8') as f:
        for i, line in enumerate(f, 1):
            for k in re.findall(r"'((?:perf|present)_[a-z0-9_]+)'", line):
                if k not in seen:
                    seen.add(k)
                    out.append((k, 'scripts/graphics_options.py:%d' % i))
    return out


def slug(text):
    s = text.strip().lower()
    s = re.sub(r'[^\w\- ]', '', s, flags=re.UNICODE)
    return s.replace(' ', '-')


def doc_files():
    """Every .md under docs/ by its path there with '/' (split docs live in docs/<stem>/, 2026-12-13); not data/."""
    out = []
    for dirpath, dirnames, filenames in os.walk(DOCS):
        dirnames[:] = sorted(d for d in dirnames if d != 'data' and not d.startswith('.'))
        rel = os.path.relpath(dirpath, DOCS).replace(os.sep, '/')
        for name in sorted(filenames):
            if name.endswith('.md'):
                out.append(name if rel == '.' else rel + '/' + name)
    return out


def headings(path):
    out, count, fence = [], defaultdict(int), False
    with open(path, encoding='utf-8', errors='replace') as f:
        for i, line in enumerate(f, 1):
            if line.startswith('```'):
                fence = not fence
            if fence:
                continue
            m = re.match(r'^(#{1,6})\s+(.*?)\s*#*\s*$', line)
            if m:
                text = m.group(2)
                base = slug(re.sub(r'`|\*\*|\[([^\]]*)\]\([^)]*\)', r'\1', text))
                n = count[base]
                count[base] += 1
                out.append((i, len(m.group(1)), base if n == 0 else '%s-%d' % (base, n), text))
    return out


def test_sites(path):
    heads = {line: anchor for line, level, anchor, text in headings(path)}
    out, anchor = [], ''
    with open(path, encoding='utf-8', errors='replace') as f:
        for i, line in enumerate(f, 1):
            if i in heads:
                anchor = heads[i]
                text = line.lstrip('#').strip()
            else:
                m = re.match(r'^\s*(?:[-*] )?\*\*(.{0,120})', line)
                if not m or not any(rx.match(m.group(1)) for rx in TEST_RES):
                    continue
                text = m.group(1)
            for tid in sorted(set(t for rx in TEST_RES for t in rx.findall(text[:60]))):
                out.append((tid, i, anchor, text[:100].replace('\t', ' ')))
    return out


def load_tsv(name):
    path = os.path.join(FACTS, name)
    if not os.path.exists(path):
        raise SystemExit('missing %s: run "patchmap.py facts" first' % os.path.relpath(path, ROOT))
    with open(path, encoding='utf-8') as f:
        return [l.rstrip('\n').split('\t') for l in f if not l.startswith('#') and l.strip()]


# ---------------------------------------------------------------- cards

def parse_card(path):
    # kbfm (2026-12-13): the Obsidian YAML form and the old one-line lists; link brackets stripped.
    with open(path, encoding='utf-8') as f:
        text = f.read()
    meta, body, errors, _ = kbfm.parse(text)
    if meta is None:
        return None, text, errors
    meta['_path'] = path
    meta['_rel'] = os.path.relpath(path, PATCHES).replace(os.sep, '/')
    return meta, body, errors


def cards():
    out = []
    for area in sorted(os.listdir(PATCHES)) if os.path.isdir(PATCHES) else []:
        d = os.path.join(PATCHES, area)
        if area.startswith('_') or not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            if name.endswith('.md'):
                meta, body, errors = parse_card(os.path.join(d, name))
                out.append((meta or {'_path': os.path.join(d, name), '_rel': '%s/%s' % (area, name)},
                            body, errors))
    return out


section = kbindex.section


def commit_hits(meta, short):
    return any(short.startswith(c) or c.startswith(short) for c in meta.get('commits', []))


# `Card:` lines in commit messages (kbindex.card_lines / parse_card_value): read anywhere in the message here (old
# commits put it mid-body); the commit-msg hook asks for it in the trailer block, where git reads trailers.
parse_card_value = kbindex.parse_card_value
card_lines = kbindex.card_lines


def commit_card_lines(revs):
    """{full hash: [Card: values]} of the commits in `revs` (not in upstream) whose message has a Card: line."""
    if not revs:
        return {}
    rc, out = run_git(ROOT, 'log', '--format=%x01%H%x02%B', '-i', '--grep=^card:', *revs, '--not', UPSTREAM)
    found = {}
    for block in out.split('\x01')[1:]:
        h, _, msg = block.partition('\x02')
        vals = card_lines(msg)
        if vals:
            found[h.strip()] = vals
    return found


def cards_for_commit(sha, cs=None):
    """([(meta, body, how)], message) for a commit: cards listing it in commits:, then cards its Card: line names."""
    cs = cs if cs is not None else cards()
    out = [(m, b, 'commits:') for m, b, _ in cs if commit_hits(m, sha)]
    _, msg = run_git(ROOT, 'log', '-1', '--format=%B', sha)
    by_id = {m.get('id', '').lower(): (m, b) for m, b, _ in cs if m.get('id')}
    for v in card_lines(msg):
        ids, _none = parse_card_value(v)
        for i in ids:
            hit = by_id.get(i.lower())
            if hit and all(hit[0] is not o[0] for o in out):
                out.append((hit[0], hit[1], 'Card: line'))
    return out, msg


# ---------------------------------------------------------------- index

def index():
    cs = cards()
    by_area = defaultdict(list)
    for meta, body, _ in cs:
        by_area[meta.get('area', '?')].append((meta, body))
    commits = {r[0]: r for r in load_tsv('commits.tsv')}
    lines = ['# Patch index (generated by `research/tools/patchmap.py index`; do not edit)', '',
             'One line per card. Open a card for invariants, interactions and evidence; look up without',
             'reading: `patchmap.py file <path>` / `switch <name>` / `commit <hash>` / `test <id>`.',
             'Card format and statuses: [README.md](README.md). W / D = default on Windows / Deck.', '',
             '%d cards.' % len(cs), '']
    for area in list(AREAS) + sorted(a for a in by_area if a not in AREAS):
        rows = by_area.get(area)
        if not rows:
            continue
        lines += ['## %s' % area, '', '_%s_' % AREAS.get(area, ''), '',
                  '| ID | Status | W / D | Branch | Switches | Title |', '|---|---|---|---|---|---|']
        for meta, _ in sorted(rows, key=lambda r: r[0].get('id', '').lower()):
            br = set()
            for c in meta.get('commits', []):
                for h, r in commits.items():
                    if h.startswith(c) or c.startswith(h):
                        br.update(r[3].split(','))
            branch = 'lab' if 'lab' in br else ('deck-lab' if 'deck-lab' in br else ','.join(sorted(br)) or '-')
            sw = ', '.join(meta.get('switches', [])[:3]) + (' …' if len(meta.get('switches', [])) > 3 else '')
            lines.append('| [%s](%s) | %s | %s / %s | %s | %s | %s |' % (
                meta.get('id', '?'), meta['_rel'], meta.get('status', '?'), meta.get('default_windows', '?'),
                meta.get('default_deck', '?'), branch, sw.replace('|', '\\|'), meta.get('title', '').replace('|', '\\|')))
        lines.append('')
    write(os.path.join(PATCHES, 'INDEX.md'), lines)

    tests = defaultdict(list)
    for tid, doc, line, anchor, text in load_tsv('tests.tsv'):
        tests[tid].append((doc, line, anchor, text))
    cited = defaultdict(list)
    for meta, _, _ in cs:
        for t in meta.get('tests', []):
            cited[t].append(meta.get('id', '?'))
    tl = ['# Test IDs (generated by `research/tools/patchmap.py index`; do not edit)', '',
          'Every doc heading that names a test run, with its anchor; cards citing the ID last.',
          'Some IDs were reused for different runs (each write-up is listed).', '',
          '| ID | Where | Text | Cards |', '|---|---|---|---|']

    def key(t):
        return [int(p) if p.isdigit() else p.lower() for p in re.split(r'(\d+)', t)]
    for tid in sorted(tests, key=key):
        for doc, line, anchor, text in tests[tid]:
            tl.append('| %s | [%s:%s](../docs/%s#%s) | %s | %s |' % (
                tid, doc, line, doc, anchor, text[:80].replace('|', '\\|'), ', '.join(cited.get(tid, []))))
    write(os.path.join(PATCHES, 'TESTS.md'), tl)
    print('index: %d cards, %d test IDs' % (len(cs), len(tests)))


def write(path, lines):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines).rstrip() + '\n')


# ---------------------------------------------------------------- issues (issue records, the generated queue)

ISSUES = os.path.join(KB, 'issues')
# Issue record states (2026-12-13): the first four are live and listed by `queue`, in this order.
ISSUE_STATES = ('in progress', 'open', 'queued', 'parked', 'done', 'dropped')
LIVE_STATES = ISSUE_STATES[:4]
PRIORITIES = ('high', 'medium', 'low')
DATE_RE = re.compile(r'^\d{4}-\d{2}-\d{2}$')


def issues(folder=None):
    """[(meta or None, body, errors, rel)] for issues/*.md, by file name; rel is 'issues/<name>.md'."""
    folder = folder or ISSUES
    out = []
    for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        if name.endswith('.md'):
            with open(os.path.join(folder, name), encoding='utf-8') as f:
                meta, body, errors, _ = kbfm.parse(f.read())
            out.append((meta, body, errors, 'issues/' + name))
    return out


def check_issues(card_ids, folder=None, docs=None):
    """[(rel, message)] for the issue records: the front matter parses, kind is issue, id = file name and no card
    has it, a known state (and priority), an integer order, YYYY-MM-DD dates, cards: name existing cards, docs:
    exist under docs/."""
    docs = docs or DOCS
    lower = {c.lower() for c in card_ids}
    out = []
    for meta, body, errors, rel in issues(folder):
        e = lambda msg, rel=rel: out.append((rel, msg))  # noqa: E731
        for x in errors:
            e('front matter: %s' % x)
        if meta is None:
            continue
        stem = rel[len('issues/'):-len('.md')]
        iid = meta.get('id', '')
        if not iid:
            e('missing id')
        elif iid != stem:
            e('id %s is not the file name (%s.md)' % (iid, stem))
        elif not ID_RE.match(iid):
            e('bad id %r' % iid)
        elif iid.lower() in lower:
            e('id %s is also a card id' % iid)
        if meta.get('kind') != 'issue':
            e('kind must be issue')
        if not meta.get('title'):
            e('missing title')
        if meta.get('state') not in ISSUE_STATES:
            e('state %r is not one of %s' % (meta.get('state'), ' / '.join(ISSUE_STATES)))
        if meta.get('priority') and meta['priority'] not in PRIORITIES:
            e('priority %r is not one of %s' % (meta['priority'], ' / '.join(PRIORITIES)))
        if 'order' in meta and not isinstance(meta['order'], int):
            e('order %r is not an integer' % (meta['order'],))
        for k in ('opened', 'updated'):
            if not DATE_RE.match(meta.get(k) or ''):
                e('%s %r is not a YYYY-MM-DD date' % (k, meta.get(k, '')))
        for c in meta.get('cards', []):
            if c not in card_ids:
                e('cards: unknown card %s' % c)
        for d in meta.get('docs', []):
            if not os.path.exists(os.path.join(docs, d.partition('#')[0])):
                e('docs: %s not found under docs/' % d)
    return out


def _issue_key(meta):
    """The queue order: `order` (records without one after), then priority (high, medium, none, low), then the
    newest `updated` first."""
    o = meta.get('order')
    rank = {'high': 0, 'medium': 1, 'low': 3}.get(meta.get('priority'), 2)
    upd = meta.get('updated') or ''
    newest = -int(upd.replace('-', '')) if DATE_RE.match(upd) else 0
    return (0, o) if isinstance(o, int) else (1, 0), rank, newest, meta.get('id', '')


def cmd_queue(folder=None, out_path=None):
    """Write docs/queue.md: the live issue records by state, one line each."""
    rows = [m for m, _, _, _ in issues(folder) if m and m.get('id')]
    by_state = defaultdict(list)
    for m in rows:
        by_state[m.get('state') if m.get('state') in ISSUE_STATES else '?'].append(m)
    counts = ', '.join('%d %s' % (len(by_state[s]), s) for s in LIVE_STATES)
    lines = ['# Work queue (generated by `tools/patchmap.py queue`; do not edit)', '',
             'The live items, one issue record each (`issues/<id>.md`: Now, Ruled out, Evidence, Timeline). Order:',
             'the user\'s current order (`order`), then priority, then the newest update. Change a record, then run',
             '`py -3.14 tools/patchmap.py queue`. The queue before 2026-12-13: [plan-work-queue.md](plan-work-queue.md).',
             '', '%d issue records: %s (%d done, %d dropped: not listed).' % (
                 len(rows), counts, len(by_state['done']), len(by_state['dropped'])), '']
    for state in list(LIVE_STATES) + ['?']:
        group = sorted(by_state.get(state, []), key=_issue_key)
        if not group:
            continue
        lines += ['## %s (%d)' % ('Unknown state (patchmap.py check)' if state == '?' else state.capitalize(),
                                  len(group)), '']
        for m in group:
            tags = ([('order %d' % m['order'])] if isinstance(m.get('order'), int) else []) + \
                ([m['priority']] if m.get('priority') else [])
            aliases = ', '.join(m.get('aliases', []))
            lines.append('- [%s](../issues/%s.md)%s: %s (%s, updated %s%s)' % (
                m['id'], m['id'], ' [%s]' % ', '.join(tags) if tags else '', m.get('title', ''),
                m.get('state', '?'), m.get('updated', '?'), '; aliases: ' + aliases if aliases else ''))
        lines.append('')
    out_path = out_path or os.path.join(DOCS, 'queue.md')
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    write(out_path, lines)
    print('queue: %d issue records (%s) -> %s' % (len(rows), counts, out_path))


# ---------------------------------------------------------------- check

def _ere(name):
    return re.sub(r'([.^$*+?()\[\]{}|\\])', r'\\\1', name)


def _chunks(items, n=150):
    items = list(items)
    for i in range(0, len(items), n):
        yield items[i:i + n]


class OtherBranches:
    """The code on the other local branches (all but the checkout's own, kb and worktree-*), for card items that
    are missing on the checkout's branch (2026-12-13: the flip-sync code is only on gtsync2-flip-sync, the HDR
    test patterns only on hdr). One git call per lookup kind, batched over all cards."""

    def __init__(self):
        _, cur = run_git(ROOT, 'symbolic-ref', '-q', '--short', 'HEAD')
        self.current = cur.strip() or None
        self.names = [b for b in local_branches()
                      if b != self.current and b != 'kb' and not b.startswith('worktree-')]

    def files(self, paths):
        """{path: [branches holding it]} (git cat-file --batch-check over branch:path)."""
        paths = sorted(set(paths))
        found = defaultdict(list)
        if paths and self.names:
            pairs = [(p, b) for p in paths for b in self.names]
            out = subprocess.run(['git', '-C', ROOT, 'cat-file', '--batch-check'],
                                 input=''.join('%s:%s\n' % (b, p) for p, b in pairs), capture_output=True,
                                 text=True, encoding='utf-8', errors='replace').stdout.splitlines()
            for (p, b), line in zip(pairs, out):
                parts = line.split()
                if len(parts) >= 2 and parts[1] in ('blob', 'tree'):
                    found[p].append(b)
        return {p: found.get(p, []) for p in paths}

    def grep(self, names, paths):
        """{(branch, path, name)}: whole-word occurrences of `names` in `paths` on the other branches."""
        hits = set()
        names = sorted(set(n for n in names if n))
        if not names or not self.names:
            return hits
        for chunk in _chunks(names):
            args = ['grep', '-o', '-I', '-w', '-F']
            for n in chunk:
                args += ['-e', n]
            _, out = run_git(ROOT, *(args + self.names + ['--'] + list(paths) + [':!gpu/third_party']))
            for line in out.splitlines():
                parts = line.split(':')
                if len(parts) >= 3:
                    hits.add((parts[0], parts[1], parts[-1]))
        return hits

    def label(self, branches):
        """'only on a, b' for a few branches; 'not on <current> (on N other branches: a, b, c +M)' for many
        (then it was removed or renamed on the checkout's branch)."""
        bs = [b for b in self.names if b in branches]
        if len(bs) <= 3:
            return 'only on ' + ', '.join(bs)
        return 'not on %s (on %d other branches: %s +%d)' % (self.current or 'HEAD', len(bs), ', '.join(bs[:3]),
                                                           len(bs) - 3)


def switches_here(names):
    """The names found in the working tree the way facts finds switches: a quoted string in the code, or a plain
    word in a build script (build.sh, CMakeLists.txt, *.ps1, ...). Covers facts older than the build-file scan
    and switches that are not GOW3_* (launcher keys such as dev_build)."""
    found, names = set(), sorted(set(names))
    for chunk in _chunks(names):
        if not chunk:
            continue
        _, out = run_git(ROOT, 'grep', '-h', '-o', '-I', '-E', '-e',
                         '["\'](%s)["\']' % '|'.join(_ere(n) for n in chunk),
                         '--', *(list(CODE_DIRS) + [':!gpu/third_party']))
        found |= set(x.strip('"\'') for x in out.split())
        args = ['grep', '-h', '-o', '-I', '-w', '-F']
        for n in chunk:
            args += ['-e', n]
        _, out = run_git(ROOT, *(args + ['--'] + list(BUILD_FILES) + [':!gpu/third_party']))
        found |= set(out.split())
    return found & set(names)


def check(list_all=False, only_area=None):
    cs = cards()
    commits = load_tsv('commits.tsv')
    switches = {r[0]: r for r in load_tsv('switches.tsv')}
    anchors = defaultdict(set)
    for doc, line, level, anchor, text in load_tsv('headings.tsv'):
        anchors[doc].add(anchor)
    tracked = set(git('ls-files').splitlines())
    errs = defaultdict(list)  # card rel ('' for the whole set) -> messages, printed in card order
    notes = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))  # rel -> branches -> kind -> names
    warns, no_digest = [], []
    ids = defaultdict(list)
    file_cache = {}
    known = set(m.get('id', '') for m, _, _ in cs)  # all areas, also when checking one
    pend_files, pend_syms, pend_sw = [], [], []

    def read(p):
        if p not in file_cache:
            try:
                with open(os.path.join(ROOT, p), encoding='utf-8', errors='replace') as f:
                    file_cache[p] = f.read()
            except OSError:
                file_cache[p] = None
        return file_cache[p]

    for meta, body, perr in cs:
        rel = meta['_rel']
        if only_area and not rel.startswith(only_area + '/'):
            continue
        e = errs[rel].append
        for x in perr:
            e('front matter: %s' % x)
        for k in REQUIRED:
            if not meta.get(k):
                e('missing %s' % k)
        cid = meta.get('id', '')
        ids[cid].append(rel)
        if cid and not ID_RE.match(cid):
            e('bad id %r' % cid)
        stem = os.path.splitext(os.path.basename(rel))[0]
        if cid and cid != stem:
            e('id %s is not the file name (%s.md)' % (cid, stem))
        digest = meta.get('digest')
        if isinstance(digest, list):
            e('digest must be one line, not a list')
        elif digest and len(digest) > DIGEST_MAX:
            e('digest is %d characters (at most %d)' % (len(digest), DIGEST_MAX))
        elif not digest and meta.get('status') in NEEDS_DIGEST:
            no_digest.append(rel)
        if meta.get('area') and meta['area'] not in AREAS:
            e('unknown area %r' % meta['area'])
        if meta.get('area') and not rel.startswith(meta['area'] + '/'):
            e('card is not in its area folder')
        if meta.get('status') and meta['status'] not in STATUS:
            e('unknown status %r' % meta['status'])
        for k in ('default_windows', 'default_deck'):
            if meta.get(k) and meta[k] not in DEFAULTS:
                e('%s must be one of %s' % (k, '/'.join(DEFAULTS)))
        if meta.get('status') == 'superseded' and not meta.get('superseded_by'):
            e('superseded without superseded_by')
        for k in ('depends_on', 'conflicts_with', 'supersedes', 'related', 'superseded_by'):
            v = meta.get(k) or []
            for ref in v if isinstance(v, list) else [v]:
                if ref not in known:
                    e('%s refers to unknown card %s' % (k, ref))
        gone = meta.get('status') in ('reverted',)
        for s in SECTIONS:
            if meta.get('status') != 'chore' and not section(body, s):
                e('empty or missing section "## %s"' % s)
        for c in meta.get('commits', []):
            if not re.match(r'^[0-9a-f]{7,40}$', c):
                e('bad commit %r' % c)
            elif not any(r[0].startswith(c) or c.startswith(r[0]) for r in commits):
                if subprocess.run(['git', '-C', ROOT, 'cat-file', '-e', c + '^{commit}'],
                                  capture_output=True).returncode != 0:
                    e('commit %s does not exist' % c)
        if not gone:
            for p in meta.get('files', []):
                if p not in tracked:
                    pend_files.append((rel, p))
            for sym in meta.get('symbols', []):
                name = sym.split('::')[-1].rstrip('()')
                rx = re.compile(r'\b%s\b' % re.escape(name))
                if not any(read(p) and rx.search(read(p)) for p in meta.get('files', [])):
                    pend_syms.append((rel, sym, name, meta.get('files', [])))
            for sw in meta.get('switches', []):
                if sw not in switches:
                    pend_sw.append((rel, sw))
        for d in meta.get('docs', []):
            doc, _, anchor = d.partition('#')
            if not os.path.exists(os.path.join(DOCS, doc)) and not os.path.exists(os.path.join(ROOT, doc)):
                e('doc %s not found' % doc)
            elif anchor and doc.endswith('.md') and os.path.exists(os.path.join(DOCS, doc)) and \
                    anchor not in anchors.get(doc, set()):
                e('anchor %s not in %s (patchmap.py doc %s lists them)' % (anchor, doc, doc))
    for cid, rels in ids.items():
        if len(rels) > 1:
            errs[''].append('id %s used by %s' % (cid, ', '.join(rels)))
    # Issue records (issues/*.md, 2026-12-13): checked with the whole set, not with one area.
    n_issues = 0 if only_area else len(issues())
    if not only_area:
        for rel, msg in check_issues(known):
            errs[rel].append(msg)

    # Items missing on the checkout's branch: a note when another local branch has them, else an error.
    other = OtherBranches()

    def missing(rel, kind, name, branches, msg):
        if branches:
            notes[rel][tuple(b for b in other.names if b in branches)][kind].append(name)
        else:
            errs[rel].append(msg)
    on = other.files(p for _, p in pend_files)
    for rel, p in pend_files:
        missing(rel, 'files', p, on[p], 'file %s not in the repo' % p)
    hits = other.grep(set(s[2] for s in pend_syms), sorted(set(f for s in pend_syms for f in s[3])))
    for rel, sym, name, files in pend_syms:
        brs = set(b for b, f, n in hits if n == name and f in files)
        missing(rel, 'symbols', sym, brs, 'symbol %s not found in the card\'s files' % sym)
    here = switches_here(sw for _, sw in pend_sw if ':' not in sw)
    rest = [(rel, sw) for rel, sw in pend_sw if sw not in here]
    hits = other.grep(set(sw for _, sw in rest if ':' not in sw), list(CODE_DIRS) + list(BUILD_FILES))
    hits |= other.grep(set(sw.split(':', 1)[1] for _, sw in rest if ':' in sw), ['gpu/shim/gow3_toggles.h'])
    for rel, sw in rest:
        name = sw.split(':', 1)[1] if ':' in sw else sw
        brs = set(b for b, f, n in hits if n == name)
        missing(rel, 'switches', sw, brs, 'switch %s not found in the code (facts)' % sw)

    # Coverage: code commits on every local branch but main, kb, worktree-* and upstream/*; a commit is carded
    # when a card lists it in commits: or its message names a card on a `Card:` line (or says `Card: none (...)`).
    covered_commits = set()
    for meta, _, _ in cs:
        for c in meta.get('commits', []):
            covered_commits.add(c[:7])
    lower = {k.lower() for k in known}
    code_rows = [r for r in commits if r[2] == 'code' and any(counted_branch(b) for b in r[3].split(','))]
    named = {h[:10]: v for h, v in commit_card_lines([b for b in local_branches() if counted_branch(b)]).items()}
    uncommitted, by_line, by_none = [], 0, 0
    for r in code_rows:
        if r[0][:7] in covered_commits:
            continue
        refs, reasons = [], []
        for v in named.get(r[0][:10], []):
            got, none = parse_card_value(v)
            refs += got
            if none is not None:
                reasons.append(none)
        if any(x.lower() in lower for x in refs):
            by_line += 1
            continue
        for x in refs:
            warns.append('commit %s [%s]: its Card: line names unknown card %s' % (r[0], r[3], x))
        if reasons:
            by_none += 1
            continue
        uncommitted.append(r)
    covered_sw = set(sw for meta, _, _ in cs for sw in meta.get('switches', []))
    unsw = [n for n, r in switches.items() if r[1] in ('ours', 'toggle', 'ini') and n not in covered_sw]

    n_err = sum(len(v) for v in errs.values())
    order = [''] + [m['_rel'] for m, _, _ in cs] + sorted(r for r in errs if r.startswith('issues/'))
    for rel in order:
        for msg in errs.get(rel, []):
            print('ERROR', '%s: %s' % (rel, msg) if rel else msg)
    n_notes = 0
    for rel in order:
        for brs, kinds in notes.get(rel, {}).items():
            n_notes += 1
            parts = []
            for kind in ('files', 'symbols', 'switches'):
                names = kinds.get(kind, [])
                if names:
                    word = kind if len(names) > 1 else kind[:-1] if kind != 'switches' else 'switch'
                    parts.append('%s %s' % (word, ', '.join(names[:4]) + (' +%d' % (len(names) - 4)
                                                                            if len(names) > 4 else '')))
            print('NOTE %s: %s: %s' % (rel, other.label(brs), '; '.join(parts)))
    for w in warns:
        print('WARN', w)
    if no_digest:
        print('WARN %d active / diagnostic / rejected cards have no digest%s' % (
            len(no_digest), ': ' + ', '.join(no_digest) if list_all else ' (check --list names them)'))
    print('\n%d cards, %d issue records, %d errors, %d notes (only on another branch than %s), %d warnings' % (
        len(cs), n_issues, n_err, n_notes, other.current or 'the detached HEAD', len(warns) + bool(no_digest)))
    print('code commits on the local branches (all but %s, worktree-*) without a card: %d of %d '
          '(carded: %d by commits:, %d by a Card: line; %d say Card: none)' % (
              ', '.join(NOT_COUNTED), len(uncommitted), len(code_rows),
              len(code_rows) - len(uncommitted) - by_line - by_none, by_line, by_none))
    print('our switches / toggles / ini keys without a card: %d of %d' % (
        len(unsw), sum(1 for r in switches.values() if r[1] in ('ours', 'toggle', 'ini'))))
    if list_all:
        for r in uncommitted:
            print('  commit %s %s [%s] %s' % (r[0], r[1], r[3], r[4][:90]))
        for n in sorted(unsw):
            print('  switch %s (%s) %s' % (n, switches[n][1], switches[n][2].split(' ')[0]))
    return 1 if n_err else 0


# ---------------------------------------------------------------- lookups

def brief(meta, body, invariants=True):
    print('%s [%s, W %s / D %s] %s  (%s)' % (meta.get('id'), meta.get('status'), meta.get('default_windows'),
          meta.get('default_deck'), meta.get('title'), 'patches/' + meta['_rel']))
    if meta.get('switches'):
        print('    switches: ' + ', '.join(meta['switches']))
    if invariants:
        inv = section(body, 'Invariants')
        for line in inv.splitlines()[:8]:
            print('    ' + line)


def cmd_file(path):
    path = path.replace('\\', '/').lstrip('./')
    hits = [(m, b) for m, b, _ in cards() if any(f == path or f.endswith('/' + path) or path.endswith(f)
                                                   for f in m.get('files', []))]
    for m, b in hits:
        brief(m, b)
    rows = [r for r in load_tsv('commits.tsv') if r[2] == 'code' and any(
        f == path or f.endswith('/' + path) for f in r[5].split(';'))]
    covered = set(c[:7] for m, _, _ in cards() for c in m.get('commits', []))
    loose = [r for r in rows if r[0][:7] not in covered]
    print('\n%d cards; %d commits touch it, %d without a card%s' % (len(hits), len(rows), len(loose),
          ':' if loose else ''))
    for r in loose[-15:]:
        print('  %s %s %s' % (r[0], r[1], r[4][:90]))


def cmd_switch(name):
    rows = [r for r in load_tsv('switches.tsv') if name.lower() in r[0].lower()]
    for r in rows:
        print('%s (%s): %s' % (r[0], r[1], r[2]))
    for m, b, _ in cards():
        if any(name.lower() in s.lower() for s in m.get('switches', [])):
            brief(m, b, invariants=False)


def cmd_commit(h):
    for r in load_tsv('commits.tsv'):
        if r[0].startswith(h[:10]) or h.startswith(r[0]):
            print('%s %s %s [%s] %s\n  files: %s' % (r[0], r[1], r[2], r[3], r[4], r[5].replace(';', ' ')))
    found, msg = cards_for_commit(h[:10])
    for m, b, how in found:
        brief(m, b)
        if how != 'commits:':
            print('    (named by the commit\'s Card: line, not in the card\'s commits:)')
    for v in card_lines(msg):
        ids, none = parse_card_value(v)
        if none is not None:
            print('commit says Card: none (%s)' % none)


def cmd_test(tid):
    for t, doc, line, anchor, text in load_tsv('tests.tsv'):
        if t.lower() == tid.lower():
            print('docs/%s:%s  #%s\n    %s' % (doc, line, anchor, text[:100]))
    for m, b, _ in cards():
        if tid in m.get('tests', []):
            brief(m, b, invariants=False)


def cmd_show(cid):
    for m, b, _ in cards():
        if m.get('id', '').lower() == cid.lower():
            with open(m['_path'], encoding='utf-8') as f:
                print(f.read())
            return
    print('no card %s; try: patchmap.py find %s' % (cid, cid))


def cmd_find(text):
    rx = re.compile(re.escape(text), re.I)
    for m, b, _ in cards():
        if rx.search(m.get('title', '')) or rx.search(b) or rx.search(m.get('id', '')):
            brief(m, b, invariants=False)


def cmd_doc(doc):
    """A doc's outline: a path under docs/ (a split doc's section: <stem>/<stem>-NN-<slug>.md), or a bare name
    (a split doc's index then also lists its sections' outlines)."""
    doc = doc.replace('\\', '/')
    doc = doc.split('docs/', 1)[1] if 'docs/' in doc else doc
    rows = load_tsv('headings.tsv')
    want = {doc} if any(d == doc for d, *_ in rows) else set()
    if '/' not in doc:
        stem = doc[:-3] if doc.endswith('.md') else doc
        want |= {d for d, *_ in rows if d == stem + '.md' or d.startswith(stem + '/')}
    last = None
    for d, line, level, anchor, text in rows:
        if d in want:
            if d != last and len(want) > 1:
                print('== docs/%s' % d)
                last = d
            print('%5s %s%s  #%s' % (line, '  ' * (int(level) - 1), text[:100], anchor))


def cmd_area(area):
    for m, b, _ in cards():
        if m.get('area') == area:
            brief(m, b, invariants=False)


# ---------------------------------------------------------------- at, why, drift

def split_spot(arg):
    """'<file>:<line|symbol>' -> (file, spot); spot '' when there is none (a Windows drive colon is kept)."""
    arg = arg.strip()
    m = re.match(r'^(.+?):([^:/\\]+)$', arg)
    if m and len(m.group(1)) > 1:
        return m.group(1), m.group(2).strip()
    return arg, ''


def resolve(path):
    """(code root, repo-relative path, absolute path) of a code file given relative to KB_CODE_ROOT or absolute
    (then its own checkout, e.g. another worktree)."""
    p = path.strip().strip('"').replace('\\', '/')
    if os.path.isabs(p):
        absolute = os.path.normpath(p)
        root = kbindex.find_root(absolute) or ROOT
    else:
        root = ROOT
        absolute = os.path.normpath(os.path.join(ROOT, p[2:] if p.startswith('./') else p))
    return root, os.path.relpath(absolute, root).replace(os.sep, '/'), absolute


def cmd_at(arg):
    """What the edit hook (kb_hook.py) shows before an edit at <file>:<line> or of <file>:<symbol>."""
    path, spot = split_spot(arg)
    root, rel, absolute = resolve(path)
    if not os.path.isfile(absolute):
        raise SystemExit('no file %s' % absolute)
    with open(absolute, encoding='utf-8', errors='replace') as f:
        src = f.read()
    idx = kbindex.card_index(PATCHES)
    file_ids = idx['file2cards'].get(rel.lower(), set())
    if rel.lower().startswith(('gpu/third_party/', 'research/', 'out/', 'dist/', 'tests/')):
        print('(the hook ignores %s: third-party, research, build output and tests are not watched)' % rel)
    if not spot:
        print(kbindex.read_summary(idx, rel, file_ids) if file_ids else
              '[kb] %s: no card lists this file; reading it shows nothing.' % rel)
        return
    fns = kbindex.functions(absolute, src)
    extra, old = (), ''
    if spot.isdigit():
        line = int(spot)
        lines = src.splitlines()
        old = lines[line - 1] if 0 < line <= len(lines) else ''
    else:
        sym = kbindex.short(spot)
        match = [x for x in fns if x[0] == spot or kbindex.short(x[0]) == sym]
        m = re.search(r'\b%s\b' % re.escape(sym), src)
        line = match[0][1] if match else (src.count('\n', 0, m.start()) + 1 if m else None)
        extra = (sym,)
    line, fn, _key, text = kbindex.edit_notes(idx, rel, src, fns, file_ids, old=old, line=line, extra_keys=extra)
    if text:
        print(text)
        return
    where = '%s:%s%s' % (rel, line or spot, ' in %s()' % fn if fn else '')
    if not file_ids:
        print('[kb] %s: no card lists this file; the edit hook stays silent.' % where)
    else:
        what = ('no card names %s()' % fn if fn else 'no card names %s' % spot if not spot.isdigit() else
                'outside any function the indexer finds, and no card names a symbol on the line')
        print('[kb] %s: %s; the edit hook stays silent. Cards on this file: %s' % (
            where, what, ', '.join(kbindex.ordered(idx, file_ids))))


def cmd_why(arg):
    """git blame of <file>:<line> -> the commit -> the card(s) listing it or named by its Card: line -> the
    card's History lines that mention the commit."""
    path, spot = split_spot(arg)
    if not spot.isdigit():
        raise SystemExit('usage: patchmap.py why <file>:<line>')
    root, rel, absolute = resolve(path)
    line = int(spot)
    rc, out = run_git(root, 'blame', '-w', '--porcelain', '-L', '%d,%d' % (line, line), '--', rel)
    if rc != 0 or not out:
        raise SystemExit('git blame %s:%d failed (not tracked, or past the end?)' % (rel, line))
    rows = out.splitlines()
    sha = rows[0].split()[0]
    info, code = {}, ''
    for r in rows[1:]:
        if r.startswith('\t'):
            code = r[1:]
            break
        k, _, v = r.partition(' ')
        info[k] = v
    fn = None
    try:
        with open(absolute, encoding='utf-8', errors='replace') as f:
            enc = kbindex.enclosing(kbindex.functions(absolute, f.read()), line)
        fn = enc[0] if enc else None
    except OSError:
        pass
    when = time.strftime('%Y-%m-%d', time.localtime(int(info.get('author-time', '0') or 0)))
    print('%s:%d%s  %s %s %s' % (rel, line, ' in %s()' % fn if fn else '', sha[:10], when,
                                 info.get('summary', '')[:90]))
    print('  > ' + code.strip()[:110])
    if set(sha) == {'0'}:
        print('  not committed yet')
        return
    if run_git(root, 'merge-base', '--is-ancestor', sha, UPSTREAM)[0] == 0:
        print('  upstream code (the commit is in %s)' % UPSTREAM)
    found, msg = cards_for_commit(sha)
    for v in card_lines(msg):
        ids, none = parse_card_value(v)
        if none is not None:
            print('  the commit says Card: none (%s)' % none)
        for i in ids:
            if not any(m.get('id', '').lower() == i.lower() for m, _, _ in found):
                print('  the commit\'s Card: line names %s: no such card' % i)
    for m, b, how in found:
        print('  card %s [%s] %s  (%s; patches/%s)' % (m.get('id'), m.get('status'), m.get('title', '')[:80],
                                                       how, m['_rel']))
        if m.get('digest'):
            print('    digest: ' + m['digest'])
        hist = [x for x in kbindex.bullets(section(b, 'History and pitfalls')) if sha[:7] in x.lower()]
        for h in hist[:4]:
            h = re.sub(r'\s+', ' ', h)
            print('    - ' + (h if len(h) <= 300 else h[:299] + '…'))
        if not hist:
            print('    (no History line names %s)' % sha[:7])
    if not found:
        idx = kbindex.card_index(PATCHES)
        file_ids = idx['file2cards'].get(rel.lower(), set())
        naming = kbindex.ordered(idx, idx['sym2cards'].get(kbindex.short(fn), set()) & file_ids) if fn else []
        on_file = kbindex.ordered(idx, file_ids)
        print('  no card lists %s and its message names none%s' % (
            sha[:7], '; cards naming %s(): %s (patchmap.py at %s:%d)' % (fn, ', '.join(naming), rel, line)
            if naming else '; cards on the file: %s%s' % (', '.join(on_file[:10]) or 'none',
                                                          ' +%d' % (len(on_file) - 10) if len(on_file) > 10 else '')))


def card_dates(cs, all_commits=False):
    """{card _rel: (unix time, how)}: when each card was last changed in the knowledge base's git history (renames
    followed). Commits touching more than MASS_EDIT cards are format passes (the Obsidian conversion, a key
    rename), not reviews: skipped unless all_commits, or unless they are all the card has (its creation). A
    `checked:` date later than that wins."""
    _, top = run_git(PATCHES, 'rev-parse', '--show-toplevel')
    top = top.strip()
    prefix = os.path.relpath(PATCHES, top).replace(os.sep, '/') + '/' if top else 'patches/'
    _, out = run_git(top or PATCHES, 'log', '--format=%x01%H%x02%ct', '-M', '--name-status', '--', prefix)

    def card_path(p):
        p = p[len(prefix):] if p.startswith(prefix) else None
        return p if p and p.count('/') == 1 and p.endswith('.md') and not p.startswith('_') else None
    alias, closed, hist = {}, set(), defaultdict(list)
    for block in out.split('\x01')[1:]:
        head, _, rest = block.partition('\n')
        sha, ct = head.split('\x02')
        entries = []
        for row in rest.splitlines():
            parts = row.split('\t')
            if len(parts) < 2:
                continue
            old, new = (parts[1], parts[2]) if parts[0][:1] in 'RC' and len(parts) > 2 else (parts[1], parts[1])
            old, new = card_path(old), card_path(new)
            if new or old:
                entries.append((parts[0][:1], old, new))
        for st, old, new in entries:
            if st == 'D' or not new or new in closed:
                continue
            cur = alias.get(new, new)
            hist[cur].append((int(ct), sha, len(entries)))
            if st in 'AR':
                closed.add(new)
            if st == 'R' and old:
                alias[old] = cur
    dates = {}
    for meta, _, _ in cs:
        h = hist.get(meta['_rel'], [])
        pick = [x for x in h if all_commits or x[2] <= MASS_EDIT]
        t, how = (pick[0][0], 'commit %s' % pick[0][1][:7]) if pick else \
            ((h[-1][0], 'created %s' % h[-1][1][:7]) if h else (time.time(), 'not committed'))
        ck = str(meta.get('checked') or '')
        if re.match(r'^\d{4}-\d{2}-\d{2}$', ck):
            tc = time.mktime(time.strptime(ck, '%Y-%m-%d')) + 86399
            if tc > t:
                t, how = tc, 'checked %s' % ck
        dates[meta['_rel']] = (t, how)
    return dates


def to_old(p, hunks, start):
    """Line `p` of a commit's new file as a line of its old file (hunks: (old_start, old_len, new_start, new_len)
    sorted). A line inside a replaced block keeps its offset in the block (clamped to the old block), so a rewrite
    of many lines does not widen a function to the whole block; inside an inserted block, a function's start maps
    past it and its end before it (a function added there then has start > end and is no longer followed)."""
    shift = 0
    for os_, ol, ns, nl in hunks:
        if nl and ns <= p < ns + nl:
            if ol == 0:
                return os_ + 1 if start else os_
            return os_ + min(p - ns, ol - 1)
        if (ns + nl - 1 if nl else ns) < p:
            shift += nl - ol
        else:
            break
    return p - shift


def touches(a, b, hunks):
    for os_, ol, ns, nl in hunks:
        if (nl and ns <= b and ns + nl - 1 >= a) or (not nl and a <= ns < b):
            return True
    return False


def head_blobs(files):
    """{path: text} of `files` at HEAD of the code checkout (one ls-tree, one cat-file --batch)."""
    _, out = run_git(ROOT, 'ls-tree', '-r', 'HEAD', '--', *files)
    shas = {}
    for row in out.splitlines():
        meta, _, path = row.partition('\t')
        parts = meta.split()
        if len(parts) == 3 and parts[1] == 'blob':
            shas[path] = parts[2]
    order = sorted(shas)
    proc = subprocess.run(['git', '-C', ROOT, 'cat-file', '--batch'], input=''.join(shas[p] + '\n' for p in order)
                          .encode(), capture_output=True)
    data, pos, texts = proc.stdout, 0, {}
    for p in order:
        nl = data.index(b'\n', pos)
        size = int(data[pos:nl].split()[2])
        texts[p] = (shas[p], data[nl + 1:nl + 1 + size].decode('utf-8', 'replace'))
        pos = nl + 1 + size + 1
    return texts


def code_history(files, since):
    """{path: [(sha, unix time, [(old_start, old_len, new_start, new_len)])]} newest first: the first-parent
    history of HEAD since `since` (merges as their diff against the first parent; whitespace-only changes such as
    the 2026-11-14 line-ending renormalization ignored)."""
    hunk_re = re.compile(r'^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@')
    _, out = run_git(ROOT, 'log', '--first-parent', '--diff-merges=first-parent', '-p', '-U0', '-w', '--no-color',
                     '--no-ext-diff', '--no-renames', '--format=%x01%H%x02%ct',
                     '--since=%s' % time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(since - 86400)),
                     'HEAD', '--', *files)
    hist = defaultdict(list)
    for block in out.split('\x01')[1:]:
        head, _, rest = block.partition('\n')
        sha, ct = head.split('\x02')
        cur, hunks = None, []
        for row in rest.splitlines():
            if row.startswith('diff --git '):
                if cur:
                    hist[cur].append((sha, int(ct), hunks))
                m = re.match(r'^diff --git a/(.*) b/(.*)$', row)
                cur, hunks = (m.group(2) if m else None), []
            elif row.startswith('@@'):
                m = hunk_re.match(row)
                if m:
                    n = lambda g: 1 if g is None else int(g)  # noqa: E731 (a missing length is 1)
                    hunks.append((int(m.group(1)), n(m.group(2)), int(m.group(3)), n(m.group(4))))
        if cur:
            hist[cur].append((sha, int(ct), hunks))
    return hist


def cmd_drift(args):
    """Cards whose functions (their symbols: the indexer finds as functions) changed in the code after the card."""
    top = 30
    if '--top' in args:
        top = int(args[args.index('--top') + 1])
    all_commits = '--all-commits' in args
    cs = [(m, b, e) for m, b, e in cards() if m.get('status') not in ('reverted', 'chore')
          and m.get('files') and m.get('symbols')]
    dates = card_dates(cs, all_commits)
    texts = head_blobs(sorted(set(f for m, _, _ in cs for f in m['files'])))
    cache_path = os.path.join(kbindex.state_dir(), 'drift-fns.pkl')
    cache = kbindex._load_pickle(cache_path) or {}
    wanted = defaultdict(set)
    for m, _, _ in cs:
        for f in m['files']:
            wanted[f] |= set(kbindex.short(s) for s in m['symbols'])
    spans, fresh = {}, {}
    for f, (sha, src) in texts.items():
        fns = cache.get(sha)
        if fns is None:
            fns = kbindex.index_source(f, src)
        fresh[sha] = fns
        spans[f] = [[kbindex.short(n), a, b] for n, a, b in fns if kbindex.short(n) in wanted[f]]
    kbindex._save_pickle(cache_path, fresh)
    tracked = [f for f in spans if spans[f]]
    since = min([dates[m['_rel']][0] for m, _, _ in cs] or [time.time()])
    hist = code_history(tracked, since)
    changed = defaultdict(list)  # (file, function) -> [(time, sha)]
    for f in tracked:
        alive = [list(s) for s in spans[f]]
        for sha, ct, hunks in hist.get(f, []):
            hunks.sort(key=lambda h: h[2])
            for s in alive:
                if s[1] <= s[2] and touches(s[1], s[2], hunks):
                    changed[(f, s[0])].append((ct, sha))
            for s in alive:
                if s[1] <= s[2]:
                    s[1], s[2] = to_old(s[1], hunks, True), to_old(s[2], hunks, False)
    rows, no_fn = [], 0
    for m, _, _ in cs:
        t, how = dates[m['_rel']]
        names = set(kbindex.short(s) for s in m['symbols'])
        fns_here = [(f, n) for f in m['files'] for n in names if any(s[0] == n for s in spans.get(f, []))]
        if not fns_here:
            no_fn += 1
            continue
        commits, per_fn = {}, defaultdict(set)
        for f, n in fns_here:
            for ct, sha in changed.get((f, n), []):
                if ct > t:
                    commits[sha] = ct
                    per_fn[n].add(sha)
        if commits:
            last = max(commits.items(), key=lambda kv: kv[1])
            rows.append((len(commits), m, t, how, last, sorted(per_fn.items(), key=lambda kv: -len(kv[1]))))
    rows.sort(key=lambda r: (-r[0], r[1]['_rel']))
    _, branch = run_git(ROOT, 'rev-parse', '--abbrev-ref', 'HEAD')
    print('drift: card functions changed in the code after the card (code: %s at HEAD, first-parent history; '
          'card date: its last knowledge-base commit%s, or checked:)' % (
              branch.strip(), '' if all_commits else ' touching at most %d cards' % MASS_EDIT))
    print('commits  card                                      card date   last change          functions (commits)')
    for n, m, t, how, last, per_fn in rows[:top]:
        fn_text = ', '.join('%s %d' % (k, len(v)) for k, v in per_fn[:4]) + (
            ' +%d' % (len(per_fn) - 4) if len(per_fn) > 4 else '')
        print('%7d  %-40s  %s  %s %s  %s' % (
            n, '%s [%s]' % (m['_rel'][:-3], m.get('status')), time.strftime('%Y-%m-%d', time.localtime(t)),
            time.strftime('%Y-%m-%d', time.localtime(last[1])), last[0][:8], fn_text))
    print('\n%d cards changed since (top %d shown) of %d with symbols; %d have no symbol the indexer finds as a '
          'function in their files.' % (len(rows), min(top, len(rows)), len(cs), no_fn))


def main(argv):
    if len(argv) < 2 or argv[1] in ('-h', '--help'):
        print(__doc__)
        return 0
    cmd, rest = argv[1], argv[2:]
    if cmd == 'facts':
        facts()
    elif cmd == 'index':
        index()
    elif cmd == 'check':
        area = next((a for a in rest if not a.startswith('-')), None)
        return check('--list' in rest, area)
    elif cmd == 'drift':
        cmd_drift(rest)
    elif cmd == 'queue':
        cmd_queue()
    elif cmd in ('at', 'why') and rest:
        # `at <file>:<spot>`, also `at <file> <spot>`
        arg = rest[0] if len(rest) == 1 else '%s:%s' % (rest[0], rest[1])
        globals()['cmd_' + cmd](arg)
    elif cmd in ('file', 'switch', 'commit', 'test', 'show', 'find', 'doc', 'area') and rest:
        globals()['cmd_' + cmd](' '.join(rest))
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
