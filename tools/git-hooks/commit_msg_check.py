"""commit-msg check (2026-12-13): a commit that touches code should name its card.

    commit_msg_check.py <message file>     (run by the commit-msg hook, in the repo being committed to)

For a commit touching src/, gpu/ (not gpu/third_party/), scripts/, launcher/ or run.py, prints a WARNING when the
message's trailer block (its last paragraph, where git reads trailers, next to Co-Authored-By) has no
`Card: <id>` (several: `Card: a, b`) or `Card: none (<reason>)` line, or names a card that does not exist in the
knowledge base (patches/<area>/<id>.md; `<area>/<id>` is accepted too). Never blocks: always exits 0, also on
its own errors. Merges, fixup!/squash! commits and messages git would abort as empty are not checked.
Card ids come from KB_DIR (default: the knowledge base this file sits in). Standard library only, Python 3.8+.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))  # tools/: kbindex (card id parsing shared with patchmap.py)

CODE_PREFIXES = ('src/', 'gpu/', 'scripts/', 'launcher/')
CODE_FILES = ('run.py',)
SKIP_PREFIXES = ('gpu/third_party/',)
TRAILER_RE = re.compile(r'^[A-Za-z0-9][A-Za-z0-9-]*:\s')
GIT_TRAILERS = ('signed-off-by: ', '(cherry picked from commit ')
HINT = ('add a trailer line to the last paragraph of the message (with Co-Authored-By), e.g.\n'
        '    Card: <id>                  (patchmap.py find <text> / file <path> to find it)\n'
        '    Card: none (<reason>)       (a build fix, a comment, ...)\n'
        '  then: git commit --amend')


def touches_code(paths):
    for p in paths:
        p = p.replace('\\', '/')
        if p.startswith(SKIP_PREFIXES):
            continue
        if p.startswith(CODE_PREFIXES) or p in CODE_FILES:
            return True
    return False


def clean_message(text, comment='#'):
    """The message as git stores it: comment lines dropped, everything below a scissors line cut."""
    out = []
    for line in text.replace('\r\n', '\n').split('\n'):
        if line.startswith(comment + ' ') and '>8' in line and line.strip(comment + ' -').startswith('>8'):
            break
        if line.startswith(comment):
            continue
        out.append(line.rstrip())
    while out and not out[-1].strip():
        out.pop()
    while out and not out[0].strip():
        out.pop(0)
    return '\n'.join(out)


def trailer_block(message):
    """The trailer lines git would read: the last paragraph (not the subject) when every line is a `Key: value`
    trailer or a continuation, or at least a quarter are and one is git's own (Signed-off-by, cherry picked)."""
    paras = [p for p in re.split(r'\n\s*\n', message) if p.strip()]
    if len(paras) < 2:
        return []
    lines = paras[-1].split('\n')
    trailers = [l for l in lines if TRAILER_RE.match(l)]
    others = [l for l in lines if not TRAILER_RE.match(l) and not l[:1].isspace()]
    if not trailers:
        return []
    if others and not (len(trailers) * 4 >= len(lines) and
                       any(l.lower().startswith(GIT_TRAILERS) for l in lines)):
        return []
    return trailers


def decide(message, paths, known_ids):
    """Warnings for a commit message (cleaned) and the paths it touches; [] = fine or not checked.
    known_ids: the card ids (None: the knowledge base is not readable, ids are then not checked)."""
    import kbindex
    if not touches_code(paths):
        return []
    first = message.split('\n', 1)[0]
    if not message.strip() or first.startswith(('fixup!', 'squash!', 'amend!')):
        return []
    lower = {i.lower() for i in known_ids} if known_ids is not None else None
    card_trailers = [l.split(':', 1)[1] for l in trailer_block(message) if l.lower().startswith('card:')]
    if not card_trailers:
        if kbindex.card_lines(message):
            return ['the Card: line is not in the trailer block (the last paragraph, with Co-Authored-By): git '
                    'does not read it as a trailer; ' + HINT]
        return ['no Card: trailer, and this commit changes code; ' + HINT]
    out = []
    for value in card_trailers:
        ids, none = kbindex.parse_card_value(value)
        if none is not None:
            if not none:
                out.append('Card: none needs a reason: Card: none (<why this change has no card>)')
            continue
        if not ids:
            out.append('empty Card: trailer; ' + HINT)
        for i in ids:
            if lower is not None and i.lower() not in lower:
                out.append('Card: %s names no card in the knowledge base (patchmap.py find %s); a new card is '
                           'fine once it is written' % (i, i))
    return out


def staged_paths():
    out = subprocess.run(['git', 'diff', '--cached', '--name-only', '--no-renames', '-z'], capture_output=True)
    if out.returncode != 0:
        return []
    return [p for p in out.stdout.decode('utf-8', 'replace').split('\0') if p]


def merging():
    out = subprocess.run(['git', 'rev-parse', '--git-path', 'MERGE_HEAD'], capture_output=True, text=True)
    return out.returncode == 0 and os.path.exists(out.stdout.strip())


def comment_char():
    out = subprocess.run(['git', 'config', 'core.commentChar'], capture_output=True, text=True)
    c = out.stdout.strip()
    return c if len(c) == 1 else '#'


def main(argv):
    try:
        if len(argv) < 2 or merging():
            return 0
        with open(argv[1], encoding='utf-8', errors='replace') as f:
            message = clean_message(f.read(), comment_char())
        import kbindex
        try:
            known = kbindex.card_ids()
        except OSError:
            known = None
        for w in decide(message, staged_paths(), known or None):
            sys.stderr.write('WARNING (commit-msg, knowledge base): %s\n' % w)
    except Exception as exc:  # never block a commit
        sys.stderr.write('commit-msg check skipped (%s: %s)\n' % (type(exc).__name__, exc))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
