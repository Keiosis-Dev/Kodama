#!/usr/bin/env python3
"""Compile actual patched staging methods and ArenaClock with simulated Vulkan resources."""
import argparse
from pathlib import Path
import subprocess
import tempfile
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('checkout',type=Path)
p.add_argument('--cxx',default='g++')
a=p.parse_args()
s=(a.checkout/'src/video_core/renderer_vulkan/vk_staging_buffer_pool.cpp').read_text()
c=(a.checkout/'src/video_core/buffer_cache/command_arena.h').read_text()
def section(src,start,end):
    if src.count(start)!=1 or src.count(end)!=1: raise ValueError('Unexpected source layout')
    return src[src.index(start):src.index(end)]
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    (root/'arena_clock.inc').write_text(section(c,'class ArenaClock {','} // namespace VideoCommon'))
    (root/'staging_methods.inc').write_text(section(s,'bool StagingBufferPool::IsFree(', 'StagingBufferRef StagingBufferPool::Request(')+section(s,'StagingBufferRef StagingBufferPool::GetStagingBuffer(', 'std::optional<StagingBufferRef> StagingBufferPool::TryGetReservedBuffer('))
    subprocess.run([a.cxx,'-std=c++20','-Wall','-Wextra','-Werror','-UNDEBUG','-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(root),str(Path(__file__).with_name('nx2_staging_lifetime_fixture.cpp')),'-o',str(root/'test')],check=True)
    subprocess.run([str(root/'test')],check=True,timeout=30)
