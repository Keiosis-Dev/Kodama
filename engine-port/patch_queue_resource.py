#!/usr/bin/env python3
"""Apply the queue/resource efficiency patch to the pinned NX2 checkout. GPL-3.0-or-later."""
from pathlib import Path
import subprocess
import sys
from prepare_nx2 import COMMIT

PATCH = Path(__file__).resolve().parent / 'patches/nx2-v113_queue_resource.patch'


def apply(root, expected=COMMIT):
    def git(*args, check=True):
        return subprocess.run(['git', '-C', str(root), *args], text=True,
                              capture_output=True, check=check)
    if git('rev-parse', 'HEAD').stdout.strip() != expected:
        raise ValueError('Wrong engine revision for queue/resource efficiency patch')
    if git('apply', '--reverse', '--check', str(PATCH), check=False).returncode == 0:
        print('Queue/resource efficiency patch already applied')
        return
    git('apply', '--check', str(PATCH))
    git('apply', str(PATCH))
    print('Applied v1.13 queue/resource efficiency patch')


if __name__ == '__main__':
    try:
        apply(Path(sys.argv[1]).resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        sys.exit(str(e) + '\n' + (getattr(e, 'stderr', '') or ''))
