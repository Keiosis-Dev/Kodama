#!/usr/bin/env python3
"""Test actual patched decoder method with host-only FFmpeg stubs (not a codec benchmark)."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('checkout', type=Path)
p.add_argument('--cxx', default='g++')
a = p.parse_args()
s = (a.checkout / 'src/video_core/host1x/ffmpeg.cpp').read_text()
start, end = 'std::shared_ptr<Frame> DecoderContext::ReceiveFrame()', 'void DecodeApi::Reset()'
if s.count(start) != 1 or s.count(end) != 1:
    raise ValueError('Unexpected decoder layout')
with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    (root / 'decoder_method.inc').write_text(s[s.index(start):s.index(end)])
    subprocess.run([a.cxx, '-std=c++20', '-Wall', '-Wextra', '-Werror', '-UNDEBUG',
                    '-fsanitize=undefined', '-fno-sanitize-recover=all', '-I', str(root),
                    str(Path(__file__).with_name('nx2_decoder_frame_fixture.cpp')), '-o', str(root / 'test')], check=True)
    subprocess.run([str(root / 'test')], check=True, timeout=30)
