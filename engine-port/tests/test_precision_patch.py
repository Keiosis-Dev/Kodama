#!/usr/bin/env python3
"""Verify exact-source timing restoration on a disposable git fixture."""
import pathlib
import subprocess
import sys
import tempfile
import shutil
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import patch_nx2_native as patcher

source = pathlib.Path(sys.argv[1]).resolve()
# CI provides the clean checkout before applying the native patch. Copy baseline
# files from HEAD, not the mutable working tree.
files = patcher.TIMING_FILES + [patcher.RENDERER + 'vk_pipeline_cache.cpp'] + patcher.FPS_FILES + patcher.TEXTURE_FILES
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    def git(*args):
        return subprocess.check_output(['git','-C',str(root),*args], stderr=subprocess.STDOUT)
    git('init','-q'); git('config','user.email','test@example.invalid'); git('config','user.name','Fixture')
    for name in files:
        target = root/name; target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(subprocess.check_output(['git','-C',str(source),'show','HEAD:'+name]))
    git('add','.'); git('commit','-qm','baseline'); patcher.COMMIT = git('rev-parse','HEAD').decode().strip()
    patcher.apply(root)
    assert patcher.pristine_timing(root)
    patcher.apply(root)
    git('apply',str(patcher.RETIRED_WAIT)); assert not patcher.pristine_timing(root)
    patcher.apply(root); assert patcher.pristine_timing(root)
    assert (root/patcher.RENDERER/'kodama_driver_cache_policy.h').is_file()
    assert (root/'src/video_core/texture_cache/kodama_texture_memory.h').is_file()
    git('apply',str(patcher.RETIRED_WAIT))
    target=root/patcher.TIMING_FILES[0]; target.write_bytes(target.read_bytes()+b'\n// local edit\n'); before=target.read_bytes()
    try: patcher.apply(root)
    except ValueError: pass
    else: raise AssertionError('accepted local edit')
    assert target.read_bytes()==before
    git('restore','--',*patcher.TIMING_FILES); (root/patcher.WAIT_HEADER).unlink()
    git('apply',str(patcher.RETIRED_WAIT)); git('add',patcher.TIMING_FILES[0])
    try: patcher.apply(root)
    except ValueError: pass
    else: raise AssertionError('accepted staged timing change')
    patcher.COMMIT='wrong'
    try: patcher.apply(root)
    except ValueError: pass
    else: raise AssertionError('accepted wrong revision')
print('Precision pacing patch: clean, repeat, rollback, local edit, staged edit, wrong revision checks passed')
