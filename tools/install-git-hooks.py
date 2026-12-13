"""Install the knowledge base's git hooks into the code repo (2026-12-13).

    py -3.14 C:/Users/Ty/MediEvil/kb/tools/install-git-hooks.py [--code-root PATH] [--dry-run] [--uninstall]

Today one hook: commit-msg (tools/git-hooks/commit-msg), which warns (never blocks) when a commit touching code
has no `Card: <id>` / `Card: none (<reason>)` trailer. It goes into the repo's common git dir (shared by every
worktree: C:/Users/Ty/MediEvil/medievil_2019_pc_port/.git/hooks), with the path of this tools/ folder written
in, so the hook finds its Python helper here. An existing commit-msg hook that is not ours is never overwritten
(the script stops with a message); ours is replaced (an update). Other hooks (post-commit: the backup mirror
push) are not touched. --uninstall removes ours only. Code root: --code-root, else KB_CODE_ROOT, else the main
checkout. Standard library only.
"""
import argparse
import os
import subprocess
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(TOOLS, 'git-hooks', 'commit-msg')
MARKER = 'medievil-kb commit-msg hook'
DEFAULT_LINE = "KB_TOOLS_DEFAULT='C:/Users/Ty/MediEvil/kb/tools'"
DEFAULT_ROOT = r'C:\Users\Ty\MediEvil\medievil_2019_pc_port'


def hooks_dir(code_root):
    """The folder git runs hooks from: core.hooksPath when set, else <common git dir>/hooks."""
    def git(*args):
        out = subprocess.run(['git', '-C', code_root] + list(args), capture_output=True, text=True)
        return out.returncode, out.stdout.strip()
    rc, common = git('rev-parse', '--git-common-dir')
    if rc != 0 or not common:
        raise SystemExit('not a git repo: %s' % code_root)
    rc, custom = git('config', 'core.hooksPath')
    if rc == 0 and custom:
        return os.path.normpath(custom if os.path.isabs(custom) else os.path.join(code_root, custom))
    return os.path.normpath(os.path.join(code_root, common, 'hooks') if not os.path.isabs(common)
                            else os.path.join(common, 'hooks'))


def hook_text(tools=TOOLS):
    with open(SOURCE, encoding='utf-8') as f:
        text = f.read().replace('\r\n', '\n')
    if DEFAULT_LINE not in text:
        raise SystemExit('%s: the KB_TOOLS_DEFAULT line is missing' % SOURCE)
    return text.replace(DEFAULT_LINE, "KB_TOOLS_DEFAULT='%s'" % tools.replace('\\', '/'))


def is_ours(path):
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            return MARKER in f.read(400)
    except OSError:
        return False


def install(hooks, dry_run=False, tools=TOOLS):
    """Returns (status, message); status 0 = done or nothing to do, 1 = refused."""
    target = os.path.join(hooks, 'commit-msg')
    text = hook_text(tools)
    if os.path.exists(target) and not is_ours(target):
        return 1, ('%s exists and is not the knowledge-base hook: not overwritten. Merge it by hand (call '
                   '%s/git-hooks/commit_msg_check.py "$1" from it) or move it away and run this again.'
                   % (target, tools.replace('\\', '/')))
    verb = 'update' if os.path.exists(target) else 'install'
    if dry_run:
        return 0, 'would %s %s' % (verb, target)
    os.makedirs(hooks, exist_ok=True)
    with open(target, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    os.chmod(target, 0o755)
    return 0, '%sed %s (helper: %s/git-hooks/commit_msg_check.py)' % (
        verb[:-1] if verb.endswith('e') else verb, target, tools.replace('\\', '/'))


def uninstall(hooks, dry_run=False):
    target = os.path.join(hooks, 'commit-msg')
    if not os.path.exists(target):
        return 0, 'no commit-msg hook in %s' % hooks
    if not is_ours(target):
        return 1, '%s is not the knowledge-base hook: left alone' % target
    if not dry_run:
        os.remove(target)
    return 0, '%s %s' % ('would remove' if dry_run else 'removed', target)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--code-root', default=os.environ.get('KB_CODE_ROOT') or DEFAULT_ROOT)
    ap.add_argument('--dry-run', action='store_true', help='say what would happen, change nothing')
    ap.add_argument('--uninstall', action='store_true', help='remove our commit-msg hook (only ours)')
    a = ap.parse_args(argv)
    hooks = hooks_dir(a.code_root)
    status, msg = (uninstall if a.uninstall else install)(hooks, a.dry_run)
    print(msg)
    return status


if __name__ == '__main__':
    sys.exit(main())
