#!/usr/bin/env python3
"""Archive committed engine source, never the working tree or local game data."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
from prepare_nx2 import COMMIT


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args], text=True).strip()


def capture(root, output, expected=COMMIT):
    revision = git(root, 'rev-parse', 'HEAD')
    if revision != expected:
        raise ValueError(f'Expected {expected}; found {revision}')
    if output.exists() or output.is_symlink():
        raise FileExistsError(f'Archive already exists: {output}')
    # Archive exact commit, even if branding or performance staging altered the worktree.
    with tempfile.TemporaryDirectory(dir=output.parent) as d:
        archive = Path(d)/'source.zip'
        subprocess.run(['git', '-C', str(root), 'archive', '--format=zip',
                        f'--output={archive}', revision], check=True)
        # Atomic, no-clobber publication on the same filesystem.
        os.link(archive, output)
    digest = hashlib.sha256()
    with output.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            digest.update(block)
    checksum = digest.hexdigest()
    print(f'Created {output} at {revision}\nSHA256 {checksum}')
    return checksum


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('checkout', type=Path)
    p.add_argument('output', type=Path)
    a = p.parse_args()
    try:
        capture(a.checkout.resolve(), a.output.absolute())
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        p.exit(1, f'{e}\n')


if __name__ == '__main__':
    main()
