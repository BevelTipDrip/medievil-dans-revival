"""Tests for the knowledge-base tools (2026-12-13): kbfm, kbindex (function indexer, notes), patchmap.py at / why /
drift / queue and the issue record check on a temporary card set and code repo, the commit-msg check and
installer, and kb_hook.py's JSON output.

    py -3.14 C:/Users/Ty/MediEvil/kb/tools/test_kbtools.py [-v]

Standard library only. Everything runs in temporary folders (KB_DIR, KB_CODE_ROOT, LOCALAPPDATA pointed there);
the real knowledge base, code repo and hook state are not touched.
"""
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile
import textwrap
import unittest

sys.dont_write_bytecode = True  # no __pycache__ next to git-hooks/commit_msg_check.py (not git-ignored)
TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TOOLS)
sys.path.insert(0, os.path.join(TOOLS, 'git-hooks'))
import kbfm  # noqa: E402
import kbindex  # noqa: E402
import commit_msg_check  # noqa: E402

PY = sys.executable
HAVE_GIT = shutil.which('git') is not None


def load_tool(name, filename):
    spec = importlib.util.spec_from_file_location(name, os.path.join(TOOLS, filename))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(textwrap.dedent(text).lstrip('\n'))


def git(cwd, *args, env=None):
    e = dict(os.environ, GIT_AUTHOR_NAME='t', GIT_AUTHOR_EMAIL='t@example.invalid', GIT_COMMITTER_NAME='t',
             GIT_COMMITTER_EMAIL='t@example.invalid', **(env or {}))
    out = subprocess.run(['git', '-C', cwd, '-c', 'core.autocrlf=false', '-c', 'commit.gpgsign=false'] + list(args),
                         capture_output=True, text=True, env=e)
    if out.returncode != 0:
        raise AssertionError('git %s: %s' % (' '.join(args), out.stderr))
    return out.stdout


CPP = '''\
#include "foo.h"
// a comment with { braces } and a fake(int x) { call
static int helper(int x) {
    const char* s = "not { a body";
    return x + 1;
}

namespace ns {
int Widget::Draw(int a, int b) const {
    if (a) {
        return helper(b);
    }
    auto f = [](int y) { return y; };
    return f(a);
}
}  // namespace ns

struct Plain {
    int v;
};

void PoolKeep() {
    int x = 0;
    x++;
}
'''

PYSRC = '''\
import os


def top(a):
    return a


class Box:
    def open(self):
        def inner():
            return 1
        return inner()

    async def close(self):
        return None
'''

CARD = '''\
---
id: {id}
title: "{title}"
area: {area}
status: {status}
platforms: all
default_windows: on
default_deck: on
origin: ours
digest: {digest}
commits: []
files:
  - src/foo.cpp
symbols:
{symbols}
switches: []
related: []
---
## What it does
{title}; the mechanism.

## Invariants
- {inv}

## Interactions
None.

## Evidence
T-X1.

## History and pitfalls
- 2026-12-01: fix built.
'''


def make_card(kb, area, cid, status, symbols, inv, digest='', title=None):
    write(os.path.join(kb, 'patches', area, cid + '.md'), CARD.format(
        id=cid, title=title or 'Card %s' % cid, area=area, status=status, digest=digest,
        symbols='\n'.join('  - ' + s for s in symbols), inv=inv))


def make_world(base):
    """A temporary knowledge base (three cards on src/foo.cpp, a landmine) and code checkout."""
    kb, code, state = (os.path.join(base, x) for x in ('kb', 'code', 'state'))
    make_card(kb, 'stage-b', 'draw-guard', 'active', ['Widget::Draw'],
              'Draw() must return before the helper when a is zero.',
              digest='Draw keeps its early return; removing it re-breaks the T-X1 flicker.')
    make_card(kb, 'stage-b', 'draw-skip', 'rejected', ['Draw'], 'Skipping Draw lost frames.',
              digest='Rejected: skipping Draw dropped frames in T-X2.')
    make_card(kb, 'memory', 'pool-keep', 'active', ['PoolKeep'], 'PoolKeep keeps its own pages.',
              digest='Kept pages go back to their own address.')
    write(os.path.join(kb, 'patches', 'LANDMINES.md'), '''
        # Landmines

        1. **The T-X1 numbers were taken with the overlay on** ([draw-guard](stage-b/draw-guard.md)).
        ''')
    write(os.path.join(code, 'run.py'), 'print(1)\n')
    os.makedirs(os.path.join(code, 'gpu'), exist_ok=True)
    write(os.path.join(code, 'gpu', 'keep.txt'), 'x\n')
    os.makedirs(os.path.join(code, 'src'), exist_ok=True)
    with open(os.path.join(code, 'src', 'foo.cpp'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(CPP)
    return kb, code, state


def tool_env(kb, code, state):
    return dict(os.environ, KB_DIR=kb, KB_CODE_ROOT=code, LOCALAPPDATA=state, KB_HOOK_OFF='0')


# ---------------------------------------------------------------- kbfm

class KbfmTest(unittest.TestCase):
    TEXT = ('---\nid: pool-keep\ntitle: "Kept pages: a recommit gets its own bytes"\nstatus: active\n'
            'default_windows: on\ncommits:\n  - 7246f88\n  - "1234567"\nfiles: []\n'
            'related:\n  - "[[draw-guard]]"\nsuperseded_by:\ndigest: Kept pages go back home.\n---\n## Body\ntext\n')

    def test_round_trip_is_byte_identical(self):
        meta, body, errors, order = kbfm.parse(self.TEXT)
        self.assertEqual(errors, [])
        self.assertEqual(meta['commits'], ['7246f88', '1234567'])
        self.assertEqual(meta['related'], ['draw-guard'])  # link brackets stripped
        self.assertEqual(meta['title'], 'Kept pages: a recommit gets its own bytes')
        self.assertEqual(kbfm.write(body, meta, order), self.TEXT)

    def test_old_one_line_lists(self):
        meta, _, errors, _ = kbfm.parse('---\nid: x\nfiles: a.c, b.c\nrelated: y, z\n---\nbody\n')
        self.assertEqual(errors, [])
        self.assertEqual(meta['files'], ['a.c', 'b.c'])
        self.assertEqual(meta['related'], ['y', 'z'])

    def test_errors_reported(self):
        meta, _, errors, _ = kbfm.parse('---\nid: x\n  - stray\nnot a key\n---\n')
        self.assertTrue(any('not "key: value"' in e for e in errors))
        self.assertIsNone(kbfm.parse('no front matter')[0])

    def test_integer_order(self):
        """An issue record's `order` is a bare integer (an Obsidian number) and survives a round trip."""
        text = '---\nid: x\nkind: issue\nstate: open\norder: 0\nopened: 2026-12-13\ncards: []\n---\n## Now\n'
        meta, body, errors, order = kbfm.parse(text)
        self.assertEqual(errors, [])
        self.assertIs(type(meta['order']), int)
        self.assertEqual(meta['order'], 0)
        self.assertEqual(kbfm.write(body, meta, order), text)
        meta['order'] = 12
        self.assertIn('\norder: 12\n', kbfm.write(body, meta, order))
        self.assertEqual(kbfm.parse('---\nid: y\norder: "3"\n---\n')[0]['order'], '3')  # quoted: text, kept


# ---------------------------------------------------------------- function indexer

class IndexerTest(unittest.TestCase):
    def test_cpp(self):
        fns = kbindex.c_functions(CPP)
        self.assertEqual([f[0] for f in fns], ['helper', 'Widget::Draw', 'PoolKeep'])
        self.assertEqual(fns[0][1:], (3, 6))
        self.assertEqual(fns[1][1:], (9, 15))  # the lambda and the if are inside, not separate
        self.assertEqual(kbindex.enclosing(fns, 12)[0], 'Widget::Draw')
        self.assertIsNone(kbindex.enclosing(fns, 19))  # struct Plain is no function
        self.assertEqual(kbindex.short('ns::Widget::Draw()'), 'Draw')

    def test_python(self):
        fns = kbindex.py_functions(PYSRC)
        self.assertEqual([f[0] for f in fns], ['top', 'Box', 'Box.open', 'Box.open.inner', 'Box.close'])
        self.assertEqual(kbindex.enclosing(fns, 11)[0], 'Box.open.inner')
        self.assertEqual(kbindex.py_functions('def broken(:\n'), [])

    def test_card_value_parsing(self):
        self.assertEqual(kbindex.parse_card_value('runtime/rwlock-fast-path; R2 updated.'), (['rwlock-fast-path'], None))
        self.assertEqual(kbindex.parse_card_value('a, "[[b]]", c.md'), (['a', 'b', 'c'], None))
        self.assertEqual(kbindex.parse_card_value('none (build fix)'), ([], 'build fix'))
        self.assertEqual(kbindex.parse_card_value('None'), ([], ''))
        self.assertEqual(kbindex.card_lines('Subject\n\nbody\nCard: x\n'), ['x'])


# ---------------------------------------------------------------- at, hook

class WorldTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='kbtest-')
        self.kb, self.code, self.state = make_world(self.tmp)
        self.env = tool_env(self.kb, self.code, self.state)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def run_tool(self, *args, stdin=None):
        out = subprocess.run([PY] + list(args), capture_output=True, text=True, encoding='utf-8',
                             input=stdin, env=self.env)
        return out.returncode, out.stdout, out.stderr


class AtTest(WorldTest):
    def test_at_line_in_carded_function(self):
        rc, out, err = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'at', 'src/foo.cpp:12')
        self.assertEqual(rc, 0, err)
        self.assertIn('src/foo.cpp:12 in Widget::Draw()', out)
        self.assertIn('* draw-guard [active', out)
        self.assertIn('digest: Draw keeps its early return', out)
        self.assertIn('- Draw() must return before the helper', out)  # the invariant naming the function
        self.assertIn('!! landmine 1: The T-X1 numbers', out)
        self.assertIn('rejected / superseded / reverted', out)
        self.assertIn('draw-skip [rejected]: Rejected: skipping Draw', out)
        self.assertIn('other cards on this file: pool-keep', out)

    def test_at_symbol_and_silent_spots(self):
        rc, out, _ = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'at', 'src/foo.cpp:PoolKeep')
        self.assertIn('src/foo.cpp:22 in PoolKeep()', out)
        self.assertIn('pool-keep [active', out)
        self.assertNotIn('draw-guard [', out.split('other cards')[0])
        rc, out, _ = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'at', 'src/foo.cpp', '4')
        self.assertIn('no card names helper()', out)
        rc, out, _ = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'at', 'src/foo.cpp:19')
        self.assertIn('outside any function', out)
        rc, out, _ = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'at', 'src/foo.cpp')
        self.assertIn('[kb] src/foo.cpp: 3 card(s), 2 live', out)
        self.assertIn('draw-guard: Draw keeps its early return', out)

    def test_at_equals_hook_text(self):
        """`at` and the hook share kbindex.edit_notes: the deny reason is the text `at` prints."""
        rc, at_out, _ = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'at', 'src/foo.cpp:PoolKeep')
        rc, hook_out, err = self.run_tool(os.path.join(TOOLS, 'kb_hook.py'), stdin=json.dumps({
            'session_id': 's-at', 'hook_event_name': 'PreToolUse', 'tool_name': 'Edit',
            'tool_input': {'file_path': os.path.join(self.code, 'src', 'foo.cpp'),
                           'old_string': 'void PoolKeep() {', 'new_string': 'void PoolKeep() { // x'}}))
        reason = json.loads(hook_out)['hookSpecificOutput']['permissionDecisionReason']
        self.assertEqual(reason.strip(), at_out.strip())


class HookTest(WorldTest):
    def hook(self, event, tool='', **ti):
        data = {'session_id': 'sess-1', 'hook_event_name': event, 'tool_name': tool, 'tool_input': ti}
        if event == 'SessionStart':
            data['source'] = ti.pop('source', 'startup')
            data.pop('tool_input')
        rc, out, err = self.run_tool(os.path.join(TOOLS, 'kb_hook.py'), stdin=json.dumps(data))
        self.assertEqual(rc, 0, err)
        return json.loads(out) if out.strip() else None

    def test_read_edit_repeat(self):
        path = os.path.join(self.code, 'src', 'foo.cpp')
        start = self.hook('SessionStart')
        self.assertIn('Knowledge-base hooks are on', start['hookSpecificOutput']['additionalContext'])

        read = self.hook('PostToolUse', 'Read', file_path=path)
        ctx = read['hookSpecificOutput']['additionalContext']
        self.assertEqual(read['hookSpecificOutput']['hookEventName'], 'PostToolUse')
        self.assertIn('[kb] src/foo.cpp: 3 card(s), 2 live: draw-guard, pool-keep', ctx)
        self.assertIn('  draw-guard: Draw keeps its early return', ctx)  # digest under its card
        self.assertIn('draw-skip [rejected]: Rejected: skipping Draw', ctx)
        self.assertIn('landmine 1: The T-X1 numbers', ctx)
        self.assertIsNone(self.hook('PostToolUse', 'Read', file_path=path))  # once per session
        part = self.hook('PostToolUse', 'Read', file_path=path, offset=8, limit=10)
        self.assertIn('Widget::Draw() lines 9-15: draw-guard, draw-skip',
                      part['hookSpecificOutput']['additionalContext'])

        edit = dict(file_path=path, old_string='        return helper(b);', new_string='        return helper(b + 1);')
        first = self.hook('PreToolUse', 'Edit', **edit)
        hs = first['hookSpecificOutput']
        self.assertEqual((hs['hookEventName'], hs['permissionDecision']), ('PreToolUse', 'deny'))
        self.assertIn('Before this edit of src/foo.cpp:11 in Widget::Draw()', hs['permissionDecisionReason'])
        self.assertIn('    digest: Draw keeps its early return', hs['permissionDecisionReason'])
        self.assertIsNone(self.hook('PreToolUse', 'Edit', **edit))  # the repeat goes through
        other = dict(file_path=path, old_string='    return x + 1;', new_string='    return x + 2;')
        self.assertIsNone(self.hook('PreToolUse', 'Edit', **other))  # helper(): no card

        again = self.hook('SessionStart', source='compact')  # a compaction resets what was shown
        self.assertIsNotNone(again)
        self.assertIsNotNone(self.hook('PreToolUse', 'Edit', **edit))
        with open(os.path.join(self.state, 'medievil-kb', 'hook.log'), encoding='utf-8') as f:
            actions = [json.loads(l)['action'] for l in f]
        self.assertIn('deny', actions)
        self.assertNotIn('error', actions)

    def test_fail_open(self):
        for stdin in ('not json', '[]', ''):
            rc, out, err = self.run_tool(os.path.join(TOOLS, 'kb_hook.py'), stdin=stdin)
            self.assertEqual((rc, out), (0, ''), err)
        missing = self.hook('PreToolUse', 'Edit', file_path=os.path.join(self.code, 'src', 'nope.cpp'),
                            old_string='a', new_string='b')
        self.assertIsNone(missing)
        self.env['KB_HOOK_OFF'] = '1'
        self.assertIsNone(self.hook('SessionStart'))


# ---------------------------------------------------------------- issue records: check, queue

ISSUE = '''\
---
id: {id}
kind: issue
title: "{title}"
state: {state}
{extra}opened: 2026-12-01
updated: {updated}
aliases:
  - alias-{id}
cards:
{cards}
{docs}---
## Now ({updated})

Text.

## Timeline

- 2026-12-01: found.
'''


def make_issue(kb, iid, state, updated='2026-12-05', extra='', cards=('draw-guard',), docs=(), fname=None):
    write(os.path.join(kb, 'issues', (fname or iid) + '.md'), ISSUE.format(
        id=iid, title='Issue %s' % iid, state=state, extra=extra, updated=updated,
        cards='\n'.join('  - "[[%s]]"' % c for c in cards) or '  []',
        docs=('docs:\n' + ''.join('  - %s\n' % d for d in docs)) if docs else ''))


class IssuesTest(WorldTest):
    def test_queue_groups_and_order(self):
        make_issue(self.kb, 'a-first', 'open', '2026-12-02', extra='order: 1\n')
        make_issue(self.kb, 'b-zero', 'in progress', '2026-12-01', extra='priority: high\norder: 0\n')
        make_issue(self.kb, 'c-new', 'open', '2026-12-10')
        make_issue(self.kb, 'd-old', 'open', '2026-12-11', extra='priority: low\n')
        make_issue(self.kb, 'e-mid', 'open', '2026-12-03', extra='priority: high\n')
        make_issue(self.kb, 'f-done', 'done')
        make_issue(self.kb, 'g-park', 'parked')
        rc, out, err = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'queue')
        self.assertEqual(rc, 0, err)
        with open(os.path.join(self.kb, 'docs', 'queue.md'), encoding='utf-8') as f:
            text = f.read()
        self.assertIn('do not edit', text.splitlines()[0])
        self.assertIn('7 issue records: 1 in progress, 4 open, 0 queued, 1 parked (1 done, 0 dropped: not listed).',
                      text)
        heads = [l for l in text.splitlines() if l.startswith('## ')]
        self.assertEqual(heads, ['## In progress (1)', '## Open (4)', '## Parked (1)'])
        ids = [l.split(']')[0][3:] for l in text.splitlines() if l.startswith('- [')]
        # order first, then priority (high, none, low), then the newest update
        self.assertEqual(ids, ['b-zero', 'a-first', 'e-mid', 'c-new', 'd-old', 'g-park'])
        self.assertNotIn('f-done', text)
        line = next(l for l in text.splitlines() if l.startswith('- [b-zero]'))
        self.assertEqual(line, '- [b-zero](../issues/b-zero.md) [order 0, high]: Issue b-zero (in progress, updated '
                               '2026-12-01; aliases: alias-b-zero)')

    def test_check_issues(self):
        pm = load_tool('pm_issues', 'patchmap.py')
        write(os.path.join(self.kb, 'docs', 'plan-ok.md'), '# Plan\n')
        make_issue(self.kb, 'good-one', 'queued', extra='order: 2\n', docs=('plan-ok.md#plan',))
        make_issue(self.kb, 'other-id', 'open', fname='file-name')
        make_issue(self.kb, 'bad-state', 'wip', extra='priority: urgent\norder: soon\n')
        make_issue(self.kb, 'bad-links', 'open', cards=('draw-guard', 'nope-card'), docs=('plan-missing.md',))
        make_issue(self.kb, 'draw-skip', 'open')  # an issue may not reuse a card's id
        write(os.path.join(self.kb, 'issues', 'broken.md'), 'no front matter\n')
        found = pm.check_issues({'draw-guard', 'draw-skip', 'pool-keep'}, os.path.join(self.kb, 'issues'),
                                os.path.join(self.kb, 'docs'))
        msgs = {}
        for rel, msg in found:
            msgs.setdefault(rel, []).append(msg)
        self.assertNotIn('issues/good-one.md', msgs)
        self.assertEqual(msgs['issues/file-name.md'], ['id other-id is not the file name (file-name.md)'])
        self.assertEqual(msgs['issues/bad-state.md'], [
            "state 'wip' is not one of in progress / open / queued / parked / done / dropped",
            "priority 'urgent' is not one of high / medium / low", "order 'soon' is not an integer"])
        self.assertEqual(msgs['issues/bad-links.md'], ['cards: unknown card nope-card',
                                                      'docs: plan-missing.md not found under docs/'])
        self.assertEqual(msgs['issues/draw-skip.md'], ['id draw-skip is also a card id'])
        self.assertEqual(msgs['issues/broken.md'], ['front matter: no front matter'])


# ---------------------------------------------------------------- why, drift (temporary git repos)

@unittest.skipUnless(HAVE_GIT, 'git not on PATH')
class GitWorldTest(WorldTest):
    def setUp(self):
        super().setUp()
        git(self.code, 'init', '-q', '-b', 'work')
        git(self.code, 'add', '-A')
        git(self.code, 'commit', '-q', '-m', 'Base', env={'GIT_COMMITTER_DATE': '2026-11-01T10:00:00',
                                                          'GIT_AUTHOR_DATE': '2026-11-01T10:00:00'})
        git(self.kb, 'init', '-q', '-b', 'kb')
        git(self.kb, 'add', '-A')
        git(self.kb, 'commit', '-q', '-m', 'Cards', env={'GIT_COMMITTER_DATE': '2026-11-10T10:00:00',
                                                         'GIT_AUTHOR_DATE': '2026-11-10T10:00:00'})

    def code_commit(self, old, new, msg, date):
        p = os.path.join(self.code, 'src', 'foo.cpp')
        with open(p, encoding='utf-8') as f:
            src = f.read()
        self.assertIn(old, src)
        with open(p, 'w', encoding='utf-8', newline='\n') as f:
            f.write(src.replace(old, new))
        git(self.code, 'commit', '-q', '-am', msg, env={'GIT_COMMITTER_DATE': date, 'GIT_AUTHOR_DATE': date})
        return git(self.code, 'rev-parse', 'HEAD').strip()

    def test_why_and_drift(self):
        # before the card: not drift; after: 2 commits in Draw (one adds lines above PoolKeep), 1 in helper (no card)
        self.code_commit('    x++;', '    x += 1;', 'PoolKeep tweak', '2026-11-05T10:00:00')
        sha = self.code_commit('        return helper(b);', '        return helper(b) * 2;',
                               'Draw doubles\n\nCard: draw-guard', '2026-11-20T10:00:00')
        self.code_commit('    return f(a);', '    int r = f(a);\n    r += 0;\n    return r;', 'Draw tail',
                         '2026-11-21T10:00:00')
        self.code_commit('    return x + 1;', '    return x + 2;', 'helper', '2026-11-22T10:00:00')
        self.code_commit('    x += 1;', '    x += 2;', 'PoolKeep again\n\nCard: none (test)', '2026-11-23T10:00:00')
        rc, out, err = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'why', 'src/foo.cpp:11')
        self.assertEqual(rc, 0, err)
        self.assertIn('src/foo.cpp:11 in Widget::Draw()  %s' % sha[:10], out)
        self.assertIn('card draw-guard [active]', out)
        self.assertIn('Card: line', out)
        self.assertIn('digest: Draw keeps its early return', out)
        rc, out, _ = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'why', 'src/foo.cpp:26')
        self.assertIn('the commit says Card: none (test)', out)

        rc, out, err = self.run_tool(os.path.join(TOOLS, 'patchmap.py'), 'drift')
        self.assertEqual(rc, 0, err)
        rows = {l.split()[1]: l for l in out.splitlines() if l[:8].strip().isdigit()}
        self.assertIn('stage-b/draw-guard', rows)
        self.assertEqual(rows['stage-b/draw-guard'].split()[0], '2')
        self.assertIn('Draw 2', rows['stage-b/draw-guard'])
        self.assertEqual(rows['memory/pool-keep'].split()[0], '1')  # the 11-05 tweak is before the card

    def test_line_mapping(self):
        pm = load_tool('pm_lines', 'patchmap.py')
        hunks = [(3, 2, 3, 5), (10, 0, 14, 2), (20, 3, 24, 0)]  # replace 2->5, insert 2, delete 3
        self.assertEqual(pm.to_old(1, hunks, True), 1)
        self.assertEqual(pm.to_old(4, hunks, True), 4)   # inside the replaced block: offset kept
        self.assertEqual(pm.to_old(7, hunks, False), 4)  # clamped to the old block's end
        self.assertEqual(pm.to_old(12, hunks, True), 9)  # after the +3 block
        self.assertEqual(pm.to_old(14, hunks, True), 11)  # an inserted line: start maps past the insert
        self.assertEqual(pm.to_old(15, hunks, False), 10)
        self.assertEqual(pm.to_old(30, hunks, True), 30 - 3 - 2 + 3)
        self.assertTrue(pm.touches(10, 20, hunks))
        self.assertFalse(pm.touches(8, 13, hunks))
        self.assertTrue(pm.touches(24, 30, hunks))  # the deletion after line 24 lies inside


# ---------------------------------------------------------------- commit-msg

class CommitMsgTest(unittest.TestCase):
    KNOWN = {'draw-guard', 'pool-keep', 'S1-v3-build'}

    def decide(self, msg, paths=('src/foo.c',), known=KNOWN):
        return commit_msg_check.decide(commit_msg_check.clean_message(msg), list(paths), known)

    def test_decisions(self):
        trailer = '\n\nCo-Authored-By: Someone <a@b.c>'
        self.assertEqual(self.decide('Subject\n\nBody.' + trailer + '\nCard: draw-guard'), [])
        self.assertEqual(self.decide('Subject\n\nCard: stage-b/draw-guard, pool-keep'), [])
        self.assertEqual(self.decide('Subject\n\nCard: s1-V3-build'), [])  # case-insensitive
        self.assertEqual(self.decide('Subject\n\nCard: none (comment only)'), [])
        self.assertEqual(self.decide('Docs only', paths=('docs/x.md', 'research/y.md')), [])
        self.assertEqual(self.decide('Third party', paths=('gpu/third_party/z.c',)), [])
        self.assertEqual(self.decide('fixup! Subject'), [])
        w = self.decide('Subject\n\nBody.' + trailer)
        self.assertTrue(w and 'no Card: trailer' in w[0])
        w = self.decide('Subject\n\nCard: draw-guard\nmore body text here.' + trailer)
        self.assertTrue(w and 'not in the trailer block' in w[0])
        w = self.decide('Subject\n\nCard: nope-card')
        self.assertTrue(w and 'nope-card names no card' in w[0])
        w = self.decide('Subject\n\nCard: none')
        self.assertTrue(w and 'needs a reason' in w[0])
        self.assertEqual(self.decide('Subject\n\nCard: anything', known=None), [])  # no knowledge base
        for p in ('run.py', 'launcher/l.py', 'scripts/s.py', 'gpu/shim/x.cpp'):
            self.assertTrue(self.decide('Subject', paths=(p,)))

    def test_clean_message(self):
        msg = 'Subject\n\n# a comment\nCard: x\n# ------------------------ >8 ------------------------\ndiff'
        self.assertEqual(commit_msg_check.clean_message(msg), 'Subject\n\nCard: x')
        self.assertEqual(commit_msg_check.trailer_block('Subject\n\nCard: x\nCo-Authored-By: y'),
                         ['Card: x', 'Co-Authored-By: y'])
        self.assertEqual(commit_msg_check.trailer_block('Card: x'), [])  # the subject is no trailer block


class InstallerTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='kbhooks-')
        self.inst = load_tool('installer', 'install-git-hooks.py')

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_install_refuse_update_uninstall(self):
        hooks = os.path.join(self.tmp, 'hooks')
        os.makedirs(hooks)
        with open(os.path.join(hooks, 'post-commit'), 'w') as f:
            f.write('#!/bin/sh\necho mirror\n')
        self.assertEqual(self.inst.install(hooks, dry_run=True)[0], 0)
        self.assertFalse(os.path.exists(os.path.join(hooks, 'commit-msg')))
        rc, msg = self.inst.install(hooks, tools='D:/kbtools')
        self.assertEqual(rc, 0, msg)
        with open(os.path.join(hooks, 'commit-msg'), 'rb') as f:
            text = f.read().decode()
        self.assertNotIn('\r', text)
        self.assertIn("KB_TOOLS_DEFAULT='D:/kbtools'", text)
        self.assertEqual(self.inst.install(hooks)[0], 0)  # ours: updated
        self.assertEqual(self.inst.uninstall(hooks)[0], 0)
        with open(os.path.join(hooks, 'commit-msg'), 'w') as f:
            f.write('#!/bin/sh\nexit 0\n')
        rc, msg = self.inst.install(hooks)
        self.assertEqual(rc, 1)
        self.assertIn('not the knowledge-base hook', msg)
        self.assertEqual(self.inst.uninstall(hooks)[0], 1)
        with open(os.path.join(hooks, 'post-commit')) as f:
            self.assertIn('mirror', f.read())

    @unittest.skipUnless(HAVE_GIT, 'git not on PATH')
    def test_hook_in_a_real_commit(self):
        """git runs the installed sh hook: a warning on stderr, and the commit is made anyway."""
        kb = os.path.join(self.tmp, 'kb')
        make_card(kb, 'memory', 'pool-keep', 'active', ['PoolKeep'], 'x')
        repo = os.path.join(self.tmp, 'repo')
        write(os.path.join(repo, 'src', 'a.c'), 'int a;\n')
        git(repo, 'init', '-q', '-b', 'work')
        rc, msg = self.inst.install(self.inst.hooks_dir(repo))
        self.assertEqual(rc, 0, msg)
        env = dict(os.environ, KB_DIR=kb, GIT_AUTHOR_NAME='t', GIT_AUTHOR_EMAIL='t@example.invalid',
                   GIT_COMMITTER_NAME='t', GIT_COMMITTER_EMAIL='t@example.invalid')
        git(repo, 'add', '-A')
        out = subprocess.run(['git', '-C', repo, 'commit', '-q', '-m', 'Add a'], capture_output=True, text=True,
                             env=env)
        self.assertEqual(out.returncode, 0, out.stderr)
        self.assertIn('WARNING (commit-msg, knowledge base): no Card: trailer', out.stderr)
        write(os.path.join(repo, 'src', 'a.c'), 'int a = 1;\n')
        out = subprocess.run(['git', '-C', repo, 'commit', '-q', '-am', 'Set a\n\nCard: pool-keep'],
                             capture_output=True, text=True, env=env)
        self.assertEqual((out.returncode, out.stderr), (0, ''))


if __name__ == '__main__':
    unittest.main()
