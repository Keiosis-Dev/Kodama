#!/usr/bin/env python3
"""Exercise real ring buffer and resource pool source with a fake GPU semaphore."""
import argparse
from pathlib import Path
import subprocess
import tempfile
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);p.add_argument('--cxx',default='g++');a=p.parse_args()
source=a.checkout.resolve()/'src'
with tempfile.TemporaryDirectory() as d:
    root=Path(d); stub=root/'video_core/renderer_vulkan/vk_master_semaphore.h';stub.parent.mkdir(parents=True)
    stub.write_text('''#pragma once
#include "common/common_types.h"
namespace Vulkan { class MasterSemaphore { public:
    u64 known=0, current=1, next=0; unsigned refreshes=0;
    u64 KnownGpuTick() const {return known;}
    u64 CurrentTick() const {return current;}
    void Refresh(){++refreshes; if(next>known)known=next;}
}; }
''')
    subprocess.run([a.cxx,'-std=c++20','-O2','-Wall','-Wextra','-Werror','-UNDEBUG','-pthread','-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(root),'-I',str(source),str(Path(__file__).with_name('nx2_queue_resource.cpp')),str(source/'video_core/renderer_vulkan/vk_resource_pool.cpp'),'-o',str(root/'test')],check=True)
    subprocess.run([str(root/'test')],check=True,timeout=30)
