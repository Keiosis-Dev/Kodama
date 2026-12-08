#!/usr/bin/env python3
"""Apply the audio/shader efficiency patch to the pinned NX2 checkout. GPL-3.0-or-later."""
from pathlib import Path
import subprocess
import sys
from prepare_nx2 import COMMIT

PATCH = Path(__file__).resolve().parent / 'patches/nx2-v115-audio-shader-efficiency.patch'


def apply(root, expected=COMMIT):
    def git(*args, check=True):
        return subprocess.run(['git', '-C', str(root), *args], text=True,
                              capture_output=True, check=check)
    if git('rev-parse', 'HEAD').stdout.strip() != expected:
        raise ValueError('Wrong engine revision for audio/shader efficiency patch')
    if git('apply', '--reverse', '--check', str(PATCH), check=False).returncode == 0:
        print('Audio/shader efficiency patch already applied')
        return
    git('apply', '--check', str(PATCH))
    git('apply', str(PATCH))
    print('Applied v1.15 audio/shader efficiency patch')


if __name__ == '__main__':
    try:
        apply(Path(sys.argv[1]).resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        sys.exit(str(e) + '\n' + (getattr(e, 'stderr', '') or ''))
