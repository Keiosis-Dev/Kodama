#!/usr/bin/env python3
"""Apply the thermal boost patch to the pinned NX2 checkout. GPL-3.0-or-later."""
from pathlib import Path
import subprocess
import sys
from prepare_nx2 import COMMIT

PATCH_DIR = Path(__file__).resolve().parent / 'patches'
PATCH = PATCH_DIR / 'nx2-v097-thermal-memory.patch'
PREVIOUS = PATCH_DIR / 'nx2-v096-thermal-boost.patch'
DELTA = PATCH_DIR / 'nx2-v097-adaptive-boost.patch'


def apply(root, expected=COMMIT):
    def git(*args, check=True):
        return subprocess.run(['git', '-C', str(root), *args], text=True,
                              capture_output=True, check=check)
    if git('rev-parse', 'HEAD').stdout.strip() != expected:
        raise ValueError('Wrong engine revision for thermal boost patch')
    if git('apply', '--reverse', '--check', str(PATCH), check=False).returncode == 0:
        print('Adaptive boost patch already applied')
        return
    candidate = DELTA if git('apply', '--reverse', '--check', str(PREVIOUS), check=False).returncode == 0 else PATCH
    git('apply', '--check', str(candidate))
    git('apply', str(candidate))
    git('apply', '--reverse', '--check', str(PATCH))
    print('Applied v0.97 adaptive boost patch')


if __name__ == '__main__':
    try:
        apply(Path(sys.argv[1]).resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        sys.exit(str(e) + '\n' + (getattr(e, 'stderr', '') or ''))
