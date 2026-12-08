#!/usr/bin/env python3
"""Apply driver result reporting after Kodama performance staging. GPL-3.0-or-later."""
import subprocess
from pathlib import Path
import sys
from prepare_nx2 import COMMIT
PATCH = Path(__file__).resolve().parent / 'patches/nx2-v094-driver-launch.patch'
def apply(root, expected=COMMIT):
    def git(*args, check=True):
        return subprocess.run(['git','-C',str(root),*args], text=True, capture_output=True, check=check)
    if git('rev-parse','HEAD').stdout.strip() != expected:
        raise ValueError('Wrong engine revision for driver launch patch')
    if git('apply','--reverse','--check',str(PATCH),check=False).returncode == 0:
        print('Driver launch patch already applied'); return
    git('apply','--check',str(PATCH))
    git('apply',str(PATCH))
    print('Applied v0.94 staged driver launch patch')
if __name__ == '__main__':
    try: apply(Path(sys.argv[1]).resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        sys.exit(str(e) + '\n' + (getattr(e,'stderr','') or ''))
