#!/usr/bin/env python3
"""Compile real modified queue methods against host-only Vulkan/scheduler stubs."""
import argparse
import pathlib
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('checkout', type=pathlib.Path)
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    source = (args.checkout / 'src/video_core/renderer_vulkan/vk_present_manager.cpp').read_text()
    # Boundaries are exact top-level declarations in the pinned source. Fail if not found.
    ranges = [('Frame* PresentManager::GetRenderFrame()', 'size_t PresentManager::MaxExtraFrames()'),
              ('void PresentManager::WaitPresent()', 'void PresentManager::UpdateHdrMetadata()')]
    methods = []
    for start, end in ranges:
        if source.count(start) != 1 or source.count(end) != 1:
            raise ValueError('Unexpected present manager layout')
        methods.append(source[source.index(start):source.index(end)])
    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        (root / 'present_methods.inc').write_text('\n'.join(methods))
        exe = root / 'test'
        fixture = pathlib.Path(__file__).with_name('nx2_present_queue_fixture.cpp')
        subprocess.run([args.cxx, '-std=c++20', '-Wall', '-Wextra', '-Werror', '-UNDEBUG',
                        '-pthread', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                        '-I', str(root), str(fixture), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], timeout=30, check=True)
    print('Presentation queue: 2 fence/return scenarios and 25 asynchronous FIFO/drain rounds passed')


if __name__ == '__main__':
    main()
