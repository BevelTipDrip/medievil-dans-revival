"""Knowledge-base hook (moved from .claude/hooks/kb_hook.py into the knowledge base, 2026-12-13): puts the patch cards
that cover a piece of code in front of the agent when it reads or edits that code, from the cards in this
knowledge base (KB_DIR, default the folder above tools/). The index, the function indexer and the note texts are
tools/kbindex.py, shared with `patchmap.py at`, so `at <file>:<line>` prints what this hook shows.

Events (configured in C:/Users/Ty/MediEvil/.claude/settings.json):
  SessionStart            a short note that the hooks are on; on compact / clear the session's "already shown" set
                          is reset, so notes come back after a compaction.
  PostToolUse  Read       a code file: a one-time summary of its cards (live ones with their digests, rejected /
                          reverted ones, landmines); a partial read (offset / limit): the cards of the functions in
                          that range, once each.
  PreToolUse   Edit|Write a code function covered by cards: the FIRST edit of it in a session is declined once with
                          the cards' notes as the reason (digest, the invariants naming it, landmines, rejected
                          attempts); text added before an edit only reaches the model after the edit ran. Repeating
                          the identical edit goes through. Later edits of it: no output.
Fail-open: any error (also a broken kbindex import), a missing repo or an unknown file lets the call through
(logged to hook.log). Off switch: environment KB_HOOK_OFF=1, or a file named "off" in the state folder.
State, caches and the log: %LOCALAPPDATA%/medievil-kb/ (session-*.json, *.pkl, hook.log as JSON lines).
"""
import json
import os
import re
import sys
import time

T0 = time.perf_counter()
STATE = os.path.join(os.environ.get('LOCALAPPDATA') or os.path.expanduser('~'), 'medievil-kb')
HOOK = os.path.abspath(__file__).replace('\\', '/')
CODE_EXT = ('.cpp', '.cc', '.c', '.h', '.hpp', '.inc', '.py', '.glsl', '.comp', '.frag', '.vert', '.ps1', '.sh')
kbindex = None  # imported in main(), inside the fail-open guard


def log(**kw):
    try:
        os.makedirs(STATE, exist_ok=True)
        kw['t'] = time.strftime('%Y-%m-%d %H:%M:%S')
        kw['ms'] = round((time.perf_counter() - T0) * 1000, 1)
        with open(os.path.join(STATE, 'hook.log'), 'a', encoding='utf-8') as f:
            f.write(json.dumps(kw) + '\n')
    except OSError:
        pass


def emit(obj):
    sys.stdout.write(json.dumps(obj))
    sys.stdout.flush()


# ---------------------------------------------------------------- session state

def state_path(data):
    sid = re.sub(r'[^\w-]', '', str(data.get('session_id', 'nosession')))[:64]
    aid = re.sub(r'[^\w-]', '', str(data.get('agent_id') or ''))[:40]
    return os.path.join(STATE, 'session-%s%s.json' % (sid, '-' + aid if aid else ''))


def load_seen(data):
    try:
        with open(state_path(data), encoding='utf-8') as f:
            return set(json.load(f))
    except (OSError, ValueError):
        return set()


def save_seen(data, seen):
    os.makedirs(STATE, exist_ok=True)
    with open(state_path(data), 'w', encoding='utf-8') as f:
        json.dump(sorted(seen), f)


def reset_session(data):
    sid = re.sub(r'[^\w-]', '', str(data.get('session_id', '')))[:64]
    if not sid or not os.path.isdir(STATE):
        return
    now = time.time()
    for e in os.scandir(STATE):
        if e.name.startswith('session-') and (e.name.startswith('session-' + sid) or
                                              now - e.stat().st_mtime > 7 * 86400):
            try:
                os.remove(e.path)
            except OSError:
                pass


# ---------------------------------------------------------------- handlers

def code_target(data):
    ti = data.get('tool_input') or {}
    path = ti.get('file_path') or ''
    if not path or not path.lower().endswith(CODE_EXT) or not os.path.isfile(path):
        return None
    root = kbindex.find_root(path)
    if not root:
        return None
    rel = os.path.relpath(path, root).replace(os.sep, '/')
    low = rel.lower()
    if low.startswith(('gpu/third_party/', 'research/', 'out/', 'dist/', 'tests/')) or low.startswith('..'):
        return None
    return root, path, rel


def on_session_start(data):
    source = data.get('source', '')
    if source in ('compact', 'clear'):
        reset_session(data)
    note = ('[kb] Knowledge-base hooks are on (%s). Reading a code file adds a short summary of the patch cards '
            'that cover it (with their one-line digests); the FIRST edit of a function that cards cover is declined '
            'once with those cards\' notes (digest, invariants, landmines, rejected attempts) - read them, then '
            'repeat the identical edit if it still fits. Lookups: %s show <id> | find <text> | file <path> | '
            'switch <NAME> | at <file>:<line> | why <file>:<line>.' % (HOOK, kbindex.PM))
    emit({'hookSpecificOutput': {'hookEventName': 'SessionStart', 'additionalContext': note}})
    log(ev='SessionStart', source=source, action='context', bytes=len(note))


def on_read(data):
    tgt = code_target(data)
    if not tgt:
        return
    root, path, rel = tgt
    idx = kbindex.card_index(state=STATE)
    file_ids = idx['file2cards'].get(rel.lower(), set())
    if not file_ids:
        log(ev='Read', file=rel, action='none')
        return
    seen = load_seen(data)
    ti = data.get('tool_input') or {}
    parts = []
    if 'file:' + rel not in seen:
        parts.append(kbindex.read_summary(idx, rel, file_ids))
        seen.add('file:' + rel)
    if ti.get('offset') or ti.get('limit'):
        with open(path, encoding='utf-8', errors='replace') as f:
            src = f.read()
        a = int(ti.get('offset') or 1)
        b = a + int(ti.get('limit') or 2000)
        for name, f0, f1 in kbindex.functions(path, src, STATE):
            if f1 < a or f0 > b:
                continue
            k = 'fnread:%s::%s' % (rel, name)
            hit = idx['sym2cards'].get(kbindex.short(name), set()) & file_ids
            if hit and k not in seen:
                seen.add(k)
                parts.append('  %s() lines %d-%d: %s' % (name, f0, f1, ', '.join(kbindex.ordered(idx, hit))))
    if not parts:
        log(ev='Read', file=rel, action='seen')
        return
    save_seen(data, seen)
    text = kbindex.cap('\n'.join(parts), kbindex.READ_CAP + kbindex.DIGEST_BUDGET + 600)
    emit({'hookSpecificOutput': {'hookEventName': 'PostToolUse', 'additionalContext': text}})
    log(ev='Read', file=rel, action='context', bytes=len(text), cards=len(file_ids))


def on_edit(data):
    tgt = code_target(data)
    if not tgt:
        return
    root, path, rel = tgt
    idx = kbindex.card_index(state=STATE)
    file_ids = idx['file2cards'].get(rel.lower(), set())
    if not file_ids:
        log(ev='Edit', file=rel, action='none')
        return
    ti = data.get('tool_input') or {}
    tool = data.get('tool_name', '')
    with open(path, encoding='utf-8', errors='replace') as f:
        src = f.read()
    seen = load_seen(data)
    if tool == 'Write':
        k = 'write:' + rel
        if k in seen:
            return
        seen.add(k)
        save_seen(data, seen)
        text = kbindex.cap('[kb] Before overwriting %s (Write replaces the whole file):\n' % rel +
                           kbindex.read_summary(idx, rel, file_ids) +
                           '\nIf the rewrite still fits, repeat the identical Write.',
                           kbindex.EDIT_CAP + kbindex.DIGEST_BUDGET)
        emit({'hookSpecificOutput': {'hookEventName': 'PreToolUse', 'permissionDecision': 'deny',
                                     'permissionDecisionReason': text}})
        log(ev='Write', file=rel, action='deny', bytes=len(text), cards=len(file_ids))
        return
    edits = ti.get('edits') if isinstance(ti.get('edits'), list) else [ti]
    fns = kbindex.functions(path, src, STATE)
    denies = []
    for e in edits:
        _line, _fn, k, text = kbindex.edit_notes(idx, rel, src, fns, file_ids,
                                                 e.get('old_string') or '', e.get('new_string') or '')
        if not k or k in seen:
            continue
        seen.add(k)
        denies.append(text)
    if not denies:
        log(ev='Edit', file=rel, action='allow')
        return
    save_seen(data, seen)
    text = kbindex.cap('\n'.join(denies), kbindex.EDIT_CAP + 800)
    emit({'hookSpecificOutput': {'hookEventName': 'PreToolUse', 'permissionDecision': 'deny',
                                 'permissionDecisionReason': text}})
    log(ev='Edit', file=rel, action='deny', bytes=len(text))


def main():
    global kbindex
    ev = tool = ''
    try:
        if os.environ.get('KB_HOOK_OFF') == '1' or os.path.exists(os.path.join(STATE, 'off')):
            return
        raw = sys.stdin.buffer.read().decode('utf-8', errors='replace')
        data = json.loads(raw) if raw.strip() else {}
        if not isinstance(data, dict):
            return
        ev, tool = data.get('hook_event_name', ''), data.get('tool_name', '')
        if ev not in ('SessionStart', 'PostToolUse', 'PreToolUse'):
            return
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import kbindex as _kbindex
        kbindex = _kbindex
        if ev == 'SessionStart':
            on_session_start(data)
        elif ev == 'PostToolUse' and tool == 'Read':
            on_read(data)
        elif ev == 'PreToolUse' and tool in ('Edit', 'Write', 'MultiEdit'):
            on_edit(data)
    except Exception as exc:  # fail open: never block a tool call on a hook error
        log(ev=ev, tool=tool, action='error', error='%s: %s' % (type(exc).__name__, exc))


if __name__ == '__main__':
    main()
    sys.exit(0)
