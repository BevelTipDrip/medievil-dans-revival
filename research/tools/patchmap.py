"""patchmap moved to the knowledge base (branch `kb`, worktree C:/Users/Ty/MediEvil/kb, 2026-12-13): this runs
kb/tools/patchmap.py with the same arguments; the code is read from this checkout (KB_CODE_ROOT)."""
import os
import subprocess
import sys

KB = os.environ.get('KB_DIR') or r'C:\Users\Ty\MediEvil\kb'
TOOL = os.path.join(KB, 'tools', 'patchmap.py')
if not os.path.isfile(TOOL):
    sys.exit('patchmap: the knowledge base is not at %s (git worktree add %s kb)' % (KB, KB))
env = dict(os.environ)
env.setdefault('KB_CODE_ROOT', os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')))
sys.exit(subprocess.call([sys.executable, TOOL] + sys.argv[1:], env=env))
