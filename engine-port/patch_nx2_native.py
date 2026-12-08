#!/usr/bin/env python3
"""Apply reviewed native changes to the exact NX2 checkout. GPL-3.0-or-later."""
import argparse
import hashlib
from pathlib import Path
import subprocess
from prepare_nx2 import COMMIT

PATCH_DIR = Path(__file__).resolve().parent / 'patches'
PATCHES = [PATCH_DIR / 'nx2-v089-driver-cache.patch', PATCH_DIR / 'nx2-v092-fps-choice.patch',
           PATCH_DIR / 'nx2-v093-texture-memory.patch']
TEXTURE_FILES = ['src/video_core/texture_cache/texture_cache.h']
FPS_FILES = [
    'src/common/settings.h',
    'src/core/hle/service/nx2_gsv.h',
    'src/core/hle/service/nx2_present_pacer.h',
    *('src/android/app/src/main/java/io/github/zortos293/eden/features/settings/' + name
      for name in ('model/IntSetting.kt', 'model/view/SettingsItem.kt', 'ui/SettingsFragmentPresenter.kt')),
]
RETIRED_WAIT = PATCH_DIR / 'nx2-v090-frame-wait.patch'
RENDERER = 'src/video_core/renderer_vulkan/'
TIMING_FILES = [RENDERER + name for name in ('vk_present_manager.cpp', 'vk_scheduler.h', 'frame_pacer.h')]
WAIT_HEADER = RENDERER + 'kodama_frame_wait.h'
# Exact v0.90 files, verified against the supplied pinned source plus the retired patch.
V090_HASHES = {
    TIMING_FILES[0]: '11d83e8f2b076931fd5c66591a08b07477667b4502b6f06c763409c4a8dff18d',
    TIMING_FILES[1]: '1d746976d69030496b0088406bf5eb643131b1bac1113f7859e783b4f23c4a61',
    WAIT_HEADER: 'd235f6c385055870e0ecabbf9ce9ebca4d45abe32baae145a3a5ed0f147f782e',
}

def git(root, *args, check=True):
    return subprocess.run(['git', '-C', str(root), *args], check=check,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

def unchanged(root, paths):
    return git(root, 'diff', '--quiet', 'HEAD', '--', *paths, check=False).returncode == 0

def pristine_timing(root):
    header = root / WAIT_HEADER
    return (unchanged(root, TIMING_FILES) and unchanged_index(root) and
            not (header.exists() or header.is_symlink()))

def apply(root):
    if git(root, 'rev-parse', 'HEAD').stdout.strip() != COMMIT:
        raise ValueError('Wrong NX2 revision; refusing to patch')
    rollback = not pristine_timing(root)
    if rollback:
        # Never reverse partially applied patches or independently edited timing files.
        if not unchanged(root, [TIMING_FILES[2]]) or not all(
            (root / name).is_file() and not (root / name).is_symlink() and
            hashlib.sha256((root / name).read_bytes()).hexdigest() == digest
            for name, digest in V090_HASHES.items()
        ):
            raise ValueError('Unexpected timing changes; refusing to overwrite them')
        if not unchanged_index(root):
            raise ValueError('Staged timing changes; use a fresh engine checkout')
        git(root, 'apply', '--reverse', '--check', str(RETIRED_WAIT))
    pending = []
    for patch in PATCHES:
        if git(root, 'apply', '--reverse', '--check', str(patch), check=False).returncode == 0:
            print(f'Native patch already applied: {patch.name}')
        else:
            pending.append(str(patch))
    if pending:
        git(root, 'apply', '--check', *pending)
    if rollback:
        git(root, 'apply', '--reverse', str(RETIRED_WAIT))
        print('Retired v0.90 blocking waits; restored upstream precision pacing')
    if pending:
        git(root, 'apply', *pending)
    if not pristine_timing(root):
        raise ValueError('Precision pacing guard failed')
    print('Verified upstream precision frame pacing; native cache, FPS choice and texture memory changes retained (v0.93)')

def unchanged_index(root):
    return git(root, 'diff', '--cached', '--quiet', 'HEAD', '--', *TIMING_FILES,
               WAIT_HEADER, check=False).returncode == 0

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('checkout', type=Path)
    a = p.parse_args()
    try:
        apply(a.checkout.resolve())
    except subprocess.CalledProcessError as e:
        p.exit(1, f'Git rejected native patch: {e.stderr}\n')
    except (OSError, ValueError) as e:
        p.exit(1, f'{e}\n')

if __name__ == '__main__':
    main()
