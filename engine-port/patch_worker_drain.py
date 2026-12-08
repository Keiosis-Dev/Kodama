#!/usr/bin/env python3
"""Apply the worker drain patch to the pinned NX2 checkout. GPL-3.0-or-later."""
from pathlib import Path
import subprocess
import sys
from prepare_nx2 import COMMIT

PATCH = Path(__file__).resolve().parent / 'patches/nx2-v095-worker-drain.patch'


def apply(root, expected=COMMIT):
    def git(*args, check=True):
        return subprocess.run(['git', '-C', str(root), *args], text=True,
                              capture_output=True, check=check)
    if git('rev-parse', 'HEAD').stdout.strip() != expected:
        raise ValueError('Wrong engine revision for worker drain patch')
    if git('apply', '--reverse', '--check', str(PATCH), check=False).returncode == 0:
        print('Worker drain patch already applied')
        return
    git('apply', '--check', str(PATCH))
    git('apply', str(PATCH))
    print('Applied v0.95 worker drain patch')


if __name__ == '__main__':
    try:
        apply(Path(sys.argv[1]).resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        sys.exit(str(e) + '\n' + (getattr(e, 'stderr', '') or ''))
