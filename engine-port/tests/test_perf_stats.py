#!/usr/bin/env python3
"""Compile exact modified stats methods against the upstream class header."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('checkout', type=Path)
p.add_argument('--cxx', default='g++')
a = p.parse_args()
src = (a.checkout / 'src/core/perf_stats.cpp').read_text()
ranges = [('void PerfStats::EndGameFrame()', 'double PerfStats::GetMeanFrametime()'),
          ('PerfStatsResults PerfStats::GetAndResetStats(', 'double PerfStats::GetLastFrameTimeScale()')]
methods = []
for start, end in ranges:
    assert src.count(start) == src.count(end) == 1
    methods.append(src[src.index(start):src.index(end)])
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    (root / 'stats_methods.inc').write_text('\n'.join(methods))
    exe = root / 'test'
    subprocess.run([a.cxx, '-std=c++20', '-Wall', '-Wextra', '-Werror', '-UNDEBUG',
                    '-pthread', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                    '-I', str(root), '-I', str(a.checkout / 'src'),
                    str(Path(__file__).with_name('nx2_perf_stats_fixture.cpp')), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], timeout=30, check=True)
